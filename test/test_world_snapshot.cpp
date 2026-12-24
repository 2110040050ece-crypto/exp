#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include "../engine/core/simulation_loop.h"
#include "../engine/world/world_snapshot.h"

static_assert(!std::is_copy_constructible_v<genesis::SimulationClock>);
static_assert(!std::is_constructible_v<genesis::WorldSnapshot, const genesis::WorldState&,
                                       const genesis::SimulationClock&>);

// Ordinary code cannot replace or duplicate a world or its subsystems.
template <class T>
constexpr bool kSealed =
    !std::is_copy_constructible_v<T> && !std::is_move_constructible_v<T> &&
    !std::is_copy_assignable_v<T> && !std::is_move_assignable_v<T> &&
    !std::is_swappable_v<T>;
static_assert(kSealed<genesis::WorldState>);
static_assert(kSealed<genesis::EntityRegistry>);
static_assert(kSealed<genesis::EventHistory>);

template <class W>
concept AssignsWorld = requires(W& w, const genesis::WorldSnapshot& s) { w = s.world(); };
template <class W>
concept AssignsEntities = requires(W& w, const genesis::WorldSnapshot& s) {
    w.ordinaryEntities() = s.world().ordinaryEntities();
};
template <class W>
concept AssignsEvents = requires(W& w, const genesis::WorldSnapshot& s) {
    w.events() = s.world().events();
};
template <class W>
concept ResetsSubsystems = requires(W& w) { w.events() = {}; } ||
                           requires(W& w) { w.ordinaryEntities() = {}; };
static_assert(!AssignsWorld<genesis::WorldState>);
static_assert(!AssignsEntities<genesis::WorldState>);
static_assert(!AssignsEvents<genesis::WorldState>);
static_assert(!ResetsSubsystems<genesis::WorldState>);
static_assert(std::is_copy_constructible_v<genesis::WorldSnapshot>);
static_assert(std::is_copy_assignable_v<genesis::WorldSnapshot>);
static_assert(std::is_nothrow_move_constructible_v<genesis::WorldSnapshot>);

// The controller keeps a reference to the world, so a temporary is refused.
template <class... World>
constexpr bool kController = std::is_constructible_v<genesis::SnapshotController,
                                                     genesis::SimulationClock&, World...>;
static_assert(kController<genesis::WorldState&>);
static_assert(kController<const genesis::WorldState&>);
static_assert(!kController<genesis::WorldState>);
static_assert(!kController<genesis::WorldState, bool>);
static_assert(!kController<const genesis::WorldState>);

namespace genesis {
struct EntityRegistryTestAccess {
    static void setNext(EntityRegistry& r, std::uint64_t v) { r.next_ = v; }
};
struct EventHistoryTestAccess {
    static void setNext(EventHistory& h, std::uint64_t v) { h.nextId_ = v; }
};
struct SimulationClockTestAccess {
    static void setLastToken(SimulationClock& c, std::uint64_t v) { c.lastToken_ = v; }
};
}

int main() {
    using namespace genesis;
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        if (!ok) { std::cerr << "FAIL: " << what << '\n'; ++failures; }
    };
    SimulationClock clock;
    WorldState world;
    {
        SnapshotController s(clock, world);
        clock.start();
        clock.pause();
        check(s.snapshots().empty(), "disabled by default");
        s.capture();
        check(s.snapshots().size() == 1, "manual capture while disabled");
        clock.resume();
        s.setSnapshotOnPause(true);
        clock.pause();
        clock.pause();
        check(s.snapshots().size() == 2, "one snapshot per genuine pause");
        clock.resume();
        check(s.snapshots().size() == 2, "resume does not capture");

        SimulationLoop loop(clock);
        loop.addSystem([&](SimulationLoop::Duration) { clock.pause(); });
        loop.run(1);
        check(s.snapshots().size() == 3 && s.snapshots().back().tick() == 1 &&
              s.snapshots().back().elapsed() == std::chrono::seconds{1},
              "pause from a system captured with metadata");
        clock.stop();
        clock.pause();
        check(s.snapshots().size() == 3, "stop does not capture");
    }
    SimulationClock other;
    {
        SnapshotController s(other, world, true);
        other.pause();
        other.start();
        check(s.snapshots().empty(), "pause before start and start do not capture");
    }
    other.pause();  // controller gone: listener must be cleared

    auto& entities = world.ordinaryEntities();
    const auto a = *entities.create();
    SnapshotController manual(other, world);
    manual.capture();
    const WorldSnapshot snap = manual.snapshots().back();
    check(snap.version() == 1 && snap.version() == WorldSnapshot::kVersion, "format version");
    entities.remove(a);
    const auto b = *entities.create();
    check(snap.world().ordinaryEntities().contains(a) &&
          !snap.world().ordinaryEntities().contains(b), "snapshot is independent");
    snap.restoreTo(world);
    check(entities.contains(a) && !entities.contains(b), "live entities restored");
    check(entities.create()->value() > b.value(), "no ID reuse after restore");

    // A snapshot cannot be restored into a different WorldState. Rejection
    // must leave both subsystems and their allocators untouched.
    WorldState fresh;
    const auto freshEntity = *fresh.ordinaryEntities().create();
    const auto freshEvent = *fresh.events().append(std::chrono::milliseconds{7},
                                                   EventClass::Minor);
    bool foreignRestoreRejected = false;
    try { snap.restoreTo(fresh); }
    catch (const std::invalid_argument&) { foreignRestoreRejected = true; }
    check(foreignRestoreRejected &&
          fresh.ordinaryEntities().contains(freshEntity) &&
          fresh.events().find(freshEvent).has_value(),
          "cross-world restore rejected without changing target");
    check(fresh.ordinaryEntities().create()->value() > freshEntity.value() &&
          *fresh.events().append(std::chrono::milliseconds{8}, EventClass::Major) >
              freshEvent,
          "rejected cross-world restore preserves target allocators");
    // Listener ownership.
    {
        SimulationClock c;
        int foreignPauses = 0;
        const auto token = c.attachObserver({[&] { ++foreignPauses; }, {}});
        bool refused = false;
        try { SnapshotController s(c, world); } catch (const std::logic_error&) { refused = true; }
        c.start();
        c.pause();
        check(token != 0 && refused && foreignPauses == 1, "foreign observer kept");
        check(!c.detachObserver(token + 1) && !c.detachObserver(0), "only owner detaches");
        check(c.detachObserver(token), "owner detaches");
        SnapshotController first(c, world, true);
        refused = false;
        try { SnapshotController second(c, world); } catch (const std::logic_error&) { refused = true; }
        c.resume();
        c.pause();
        check(refused && first.snapshots().size() == 1, "first controller unaffected");
    }

    // Retention hooks: only on request.
    {
        SimulationClock c;
        SnapshotController s(c, world);
        c.start();
        s.capture();
        c.tick();
        s.capture();
        check(s.snapshots().size() == 2, "nothing removed automatically");
        bool threw = false;
        try { s.applyRetention({}); } catch (const std::invalid_argument&) { threw = true; }
        check(threw, "empty policy rejected");
        check(s.applyRetention([](const WorldSnapshot& x) { return x.tick() > 0; }) == 1 &&
              s.snapshots().size() == 1 && s.snapshots()[0].tick() == 1, "policy applied");
    }

    // A mid-tick pause or manual request sees the whole tick.
    {
        SimulationClock c;
        WorldState w;
        SimulationLoop loop(c);
        SnapshotController s(c, w, true);
        std::optional<EntityId> late;
        std::size_t sizeDuringTick = 99;
        loop.addSystem([&](SimulationLoop::Duration) {
            c.pause();
            c.resume();
            c.pause();
            s.capture();
        });
        loop.addSystem([&](SimulationLoop::Duration) {
            late = w.ordinaryEntities().create();
            sizeDuringTick = s.snapshots().size();
        });
        c.start();
        loop.run(1);
        check(sizeDuringTick == 0, "nothing captured mid-tick");
        check(s.snapshots().size() == 3, "two transitions and one manual request");
        for (const auto& x : s.snapshots()) {
            check(x.world().ordinaryEntities().contains(*late), "complete tick captured");
        }
    }

    // A tick that throws is never captured.
    {
        SimulationClock c;
        SimulationLoop loop(c);
        SnapshotController s(c, world, true);
        loop.addSystem([&](SimulationLoop::Duration) {
            c.pause();
            throw std::runtime_error("system failed");
        });
        c.start();
        bool threw = false;
        try { loop.step(); } catch (const std::runtime_error&) { threw = true; }
        check(threw && !c.updating() && c.updateFailed(), "failure recorded");
        check(s.snapshots().empty() && !s.capture() && s.snapshots().empty(),
              "partial tick not captured");
    }
    // Requests made before a later system throws are discarded, not "missed".
    {
        SimulationClock c;
        SimulationLoop loop(c);
        SnapshotController s(c, world, true);
        bool accepted = false;
        loop.addSystem([&](SimulationLoop::Duration) {
            c.pause();             // automatic request
            accepted = s.capture();  // manual request
        });
        loop.addSystem([](SimulationLoop::Duration) {
            throw std::runtime_error("later system failed");
        });
        c.start();
        s.capture();  // taken before the tick, so it is kept
        bool threw = false;
        try { loop.step(); } catch (const std::runtime_error&) { threw = true; }
        check(threw && accepted && c.updateFailed(), "tick failed after requests");
        check(s.snapshots().size() == 1 && s.snapshots()[0].tick() == 0,
              "pending requests discarded, earlier snapshot kept");
        check(s.missedCaptures() == 0, "discarded requests are not missed captures");
        check(!s.capture() && s.snapshots().size() == 1, "later capture refused");
    }

    // Observer tokens run out without wrapping.
    {
        SimulationClock c;
        constexpr auto kMax = std::numeric_limits<std::uint64_t>::max();
        SimulationClockTestAccess::setLastToken(c, kMax - 1);
        const auto last = c.attachObserver({});
        check(last == kMax && c.detachObserver(last), "final token issued");
        check(c.attachObserver({}) == 0 && c.attachObserver({}) == 0, "exhausted");
        check(!c.detachObserver(0), "zero is never a token");
        bool refused = false;
        try { SnapshotController s(c, world); } catch (const std::logic_error&) { refused = true; }
        check(refused, "controller refused when tokens are exhausted");
    }

    // Documented recovery after a failed tick.
    {
        WorldState w;
        const auto kept = *w.ordinaryEntities().create();
        std::optional<WorldSnapshot> good;
        std::optional<EntityId> partial;
        {
            SimulationClock c;
            SimulationLoop loop(c);
            SnapshotController s(c, w);
            c.start();
            s.capture();
            loop.addSystem([&](SimulationLoop::Duration) {
                partial = w.ordinaryEntities().create();
                throw std::runtime_error("system failed");
            });
            try { loop.step(); } catch (const std::runtime_error&) {}
            good = s.snapshots().back();
        }
        good->restoreTo(w);
        SimulationClock c;
        SnapshotController s(c, w);
        check(w.ordinaryEntities().contains(kept) && !w.ordinaryEntities().contains(*partial),
              "partial change removed");
        check(s.capture(), "new clock can capture");
        check(w.ordinaryEntities().create()->value() > partial->value(), "no ID reuse");
    }
    // Event history is captured and restored with the entities.
    {
        using ms = std::chrono::milliseconds;
        SimulationClock c;
        WorldState w;
        SnapshotController s(c, w);
        EventHistory& history = w.events();
        const auto entity = *w.ordinaryEntities().create();
        const auto first = *history.append(ms{10}, EventClass::Major);
        const auto second = *history.append(ms{20}, EventClass::Minor);
        const auto third = *history.append(ms{20}, EventClass::Major);
        history.apply([&](const EventRecord& e) {
            return e.id == first ? Retention::Archive : Retention::Keep;
        });
        s.capture();
        const WorldSnapshot snap = s.snapshots().back();

        // Add, archive, discard and remove after the capture.
        const auto later = *history.append(ms{5}, EventClass::Minor);
        history.apply([&](const EventRecord& e) {
            return e.id == second ? Retention::Discard : Retention::Archive;
        });
        w.ordinaryEntities().remove(entity);

        auto matches = [&](const EventHistory& h) {
            const auto r = h.records();
            return r.size() == 3 &&
                   r[0].id == first && r[0].time == ms{10} &&
                   r[0].category == EventClass::Major && r[0].archived &&
                   r[1].id == second && r[1].time == ms{20} &&
                   r[1].category == EventClass::Minor && !r[1].archived &&
                   r[2].id == third && r[2].time == ms{20} &&
                   r[2].category == EventClass::Major && !r[2].archived;
        };
        check(matches(snap.world().events()), "snapshot independent of later changes");
        c.start();
        c.tick();
        snap.restoreTo(w);
        check(matches(w.events()), "records and archived status restored");
        check(w.ordinaryEntities().contains(entity), "entity restored with events");
        check(history.append(ms{30}, EventClass::Minor) == later + 1, "event ID not reused");
        check(c.tickCount() == 1 && c.elapsed() == std::chrono::seconds{1} &&
              c.state() == SimulationClock::State::Running, "clock not restored");

        WorldState fresh;
        const auto freshEntity = *fresh.ordinaryEntities().create();
        const auto freshEvent = *fresh.events().append(ms{5}, EventClass::Minor);
        bool rejected = false;
        try { snap.restoreTo(fresh); }
        catch (const std::invalid_argument&) { rejected = true; }
        check(rejected && fresh.ordinaryEntities().contains(freshEntity) &&
              fresh.events().find(freshEvent).has_value() &&
              fresh.events().records().size() == 1,
              "foreign timeline restore rejected without mutation");

        // Exhaustion in the live world survives restoring an earlier snapshot.
        EventHistoryTestAccess::setNext(history, 0);
        EntityRegistryTestAccess::setNext(w.ordinaryEntities(), 0);
        snap.restoreTo(w);
        check(!history.append(ms{40}, EventClass::Major) &&
              !w.ordinaryEntities().create(), "live exhaustion kept");

        // Exhaustion captured in a snapshot remains exhausted when restored
        // into its own source world. Cross-world restoration is rejected.
        s.capture();
        s.snapshots().back().restoreTo(w);
        check(!w.events().append(ms{40}, EventClass::Major) &&
              !w.ordinaryEntities().create(), "captured exhaustion kept");
    }

    // Snapshot copies and moves stay usable and independent of the live world.
    {
        SimulationClock c;
        WorldState w;
        SnapshotController s(c, w);
        const auto id = *w.ordinaryEntities().create();
        w.events().append(std::chrono::milliseconds{1}, EventClass::Major);
        s.capture();
        WorldSnapshot source = s.snapshots().back();
        const WorldSnapshot moved = std::move(source);
        s.capture();
        source = s.snapshots().back();
        w.ordinaryEntities().remove(id);
        w.events().apply([](const EventRecord&) { return Retention::Discard; });
        s.applyRetention([](const WorldSnapshot&) { return false; });
        for (const WorldSnapshot* x : {&moved, static_cast<const WorldSnapshot*>(&source)}) {
            check(x->world().ordinaryEntities().contains(id) &&
                  x->world().events().records().size() == 1, "copy outlives and is frozen");
        }
        moved.restoreTo(w);
        check(w.ordinaryEntities().contains(id) && w.events().records().size() == 1,
              "copied snapshot retains source-world identity");
    }

    // Restoring rolls the event timeline back to exactly the selected snapshot.
    {
        using ms = std::chrono::milliseconds;
        SimulationClock c;
        WorldState w;
        SnapshotController s(c, w);
        EventHistory& history = w.events();
        auto same = [](const EventHistory& a, const EventHistory& b) {
            const auto x = a.records(), y = b.records();
            if (x.size() != y.size()) return false;
            for (std::size_t i = 0; i < x.size(); ++i) {
                if (x[i].id != y[i].id || x[i].time != y[i].time ||
                    x[i].category != y[i].category || x[i].archived != y[i].archived) return false;
            }
            return true;
        };

        history.append(ms{10}, EventClass::Major);
        history.append(ms{20}, EventClass::Minor);
        s.capture();
        const WorldSnapshot early = s.snapshots().back();

        const auto major = *history.append(ms{30}, EventClass::Major);
        const auto minor = *history.append(ms{15}, EventClass::Minor);  // earlier time
        history.apply([](const EventRecord&) { return Retention::Archive; });
        s.capture();
        const WorldSnapshot late = s.snapshots().back();

        early.restoreTo(w);
        check(same(history, early.world().events()), "timeline matches early snapshot");
        check(!history.find(major) && !history.find(minor) &&
              history.recordsBetween(ms{21}, ms{100}).empty(), "later events removed");
        const auto next = *history.append(ms{25}, EventClass::Major);
        check(next > major && next > minor, "rolled-back IDs not reused");

        // Selecting the later snapshot brings back its timeline, not the new event.
        late.restoreTo(w);
        check(same(history, late.world().events()) && !history.find(next) &&
              history.find(minor)->archived, "timeline matches late snapshot");
        early.restoreTo(w);
        early.restoreTo(w);
        check(same(history, early.world().events()), "repeat restore is stable");
        check(*history.append(ms{40}, EventClass::Minor) > next, "IDs stay monotonic");
    }

    // A pristine new world, and a replacement at the same address, are both
    // different instances from the one that created the snapshot.
    {
        using ms = std::chrono::milliseconds;
        SimulationClock c;
        std::optional<WorldState> owner;
        owner.emplace();
        std::optional<WorldSnapshot> taken;
        {
            SnapshotController s(c, *owner);
            owner->ordinaryEntities().create();
            owner->events().append(ms{10}, EventClass::Major);
            s.capture();
            taken = s.snapshots().back();
        }
        auto rejected = [&](WorldState& target) {
            try { taken->restoreTo(target); } catch (const std::invalid_argument&) { return true; }
            return false;
        };
        WorldState pristine;
        check(rejected(pristine) && pristine.events().records().empty() &&
              pristine.ordinaryEntities().create()->value() == 1 &&
              pristine.events().append(ms{1}, EventClass::Major) == 1,
              "pristine world rejected and unchanged");
        owner.reset();
        owner.emplace();
        check(rejected(*owner) && owner->events().records().empty(),
              "recreated world rejected");
    }

    // A retention policy may capture, or apply retention again, while it runs.
    {
        SimulationClock c;
        WorldState w;
        SnapshotController s(c, w);
        c.start();
        s.capture();  // tick 0
        c.tick();
        s.capture();  // tick 1
        std::size_t asked = 0;
        const auto removed = s.applyRetention([&](const WorldSnapshot& x) {
            ++asked;
            for (int i = 0; i < 8; ++i) s.capture();  // forces reallocation
            return x.tick() != 0;
        });
        check(asked == 2 && removed == 1 && s.snapshots().size() == 17,
              "captures made by the policy are kept");

        const auto before = s.snapshots().size();
        bool nested = false;
        const auto outer = s.applyRetention([&](const WorldSnapshot& x) {
            if (!nested) {
                nested = true;
                s.applyRetention([](const WorldSnapshot&) { return false; });
            }
            return x.tick() == 1;
        });
        check(before == 17 && outer == 0 && s.snapshots().empty(), "nested retention");

        s.capture();
        s.capture();
        int calls = 0;
        bool threw = false;
        try {
            s.applyRetention([&](const WorldSnapshot&) -> bool {
                if (++calls == 2) throw std::runtime_error("policy failed");
                return false;
            });
        } catch (const std::runtime_error&) { threw = true; }
        check(threw && s.snapshots().size() == 2, "throwing retention removes nothing");
    }
    return failures ? 1 : 0;
}
