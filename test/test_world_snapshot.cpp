#include <iostream>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include "../engine/core/simulation_loop.h"
#include "../engine/world/world_snapshot.h"

static_assert(!std::is_copy_constructible_v<genesis::SimulationClock>);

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
    const WorldSnapshot snap(world, other);
    entities.remove(a);
    const auto b = *entities.create();
    check(snap.world().ordinaryEntities().contains(a) &&
          !snap.world().ordinaryEntities().contains(b), "snapshot is independent");
    snap.restoreTo(world);
    check(entities.contains(a) && !entities.contains(b), "live entities restored");
    check(entities.create()->value() > b.value(), "no ID reuse after restore");

    WorldState fresh;
    snap.restoreTo(fresh);
    check(fresh.ordinaryEntities().contains(a) &&
          *fresh.ordinaryEntities().create() == b, "fresh world restored exactly");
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
    return failures ? 1 : 0;
}
