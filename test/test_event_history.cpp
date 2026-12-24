#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#include "../engine/world/world_state.h"

namespace genesis {
struct EventHistoryTestAccess {
    static void setNext(EventHistory& h, std::uint64_t v) { h.nextId_ = v; }
};
}

template <class T> concept CanAppend = requires(T& w) {
    w.events().append(std::chrono::milliseconds{0}, genesis::EventClass::Major);
};
static_assert(CanAppend<genesis::WorldState>);
static_assert(!CanAppend<const genesis::WorldState>);

int main() {
    using namespace genesis;
    using ms = std::chrono::milliseconds;
    WorldState world;
    EventHistory& h = world.events();
    const auto late = *h.append(ms{20}, EventClass::Major);
    const auto early = *h.append(ms{10}, EventClass::Minor);
    auto r = h.records();
    bool ok = r.size() == 2 && r[0].id == early && r[1].id == late &&
              r[0].category == EventClass::Minor && r[1].category == EventClass::Major;
    h.apply([](const EventRecord& e) {
        return e.category == EventClass::Minor ? Retention::Discard : Retention::Archive;
    });
    r = h.records();
    ok = ok && r.size() == 1 && r[0].id == late && r[0].archived &&
         h.append(ms{30}, EventClass::Minor) == 3;
    ok = ok && std::as_const(world).events().records().size() == 2;

    constexpr auto kMax = std::numeric_limits<std::uint64_t>::max();
    EventHistoryTestAccess::setNext(h, kMax);
    ok = ok && h.append(ms{40}, EventClass::Major) == kMax &&
         !h.append(ms{50}, EventClass::Major) && !h.append(ms{60}, EventClass::Minor) &&
         h.records().size() == 3;
    // Discarding records does not make their IDs available again.
    h.apply([](const EventRecord&) { return Retention::Discard; });
    ok = ok && h.records().empty() && !h.append(ms{70}, EventClass::Major);
    if (!ok) std::cerr << "FAIL: event history\n";

    int failures = ok ? 0 : 1;
    auto check = [&](bool pass, const char* what) {
        if (!pass) { std::cerr << "FAIL: " << what << '\n'; ++failures; }
    };

    // Retrieval by identifier and by simulation time.
    {
        EventHistory log;
        const auto c = *log.append(ms{30}, EventClass::Major);
        const auto a = *log.append(ms{10}, EventClass::Minor);
        const auto b1 = *log.append(ms{20}, EventClass::Major);
        const auto b2 = *log.append(ms{20}, EventClass::Minor);
        const EventHistory& view = log;

        const auto found = view.find(a);
        check(found && found->id == a && found->time == ms{10} &&
              found->category == EventClass::Minor, "find by ID");
        check(!view.find(0) && !view.find(c + 100), "unknown ID");

        const auto at = view.recordsBetween(ms{20}, ms{20});
        check(at.size() == 2 && at[0].id == b1 && at[1].id == b2, "exact time, ID order");
        const auto range = view.recordsBetween(ms{10}, ms{20});
        check(range.size() == 3 && range[0].id == a && range[2].id == b2, "inclusive range");
        check(view.recordsBetween(ms{11}, ms{19}).empty() &&
              view.recordsBetween(ms{30}, ms{10}).empty(), "empty and reversed ranges");

        log.apply([&](const EventRecord& e) {
            return e.id == a ? Retention::Discard : Retention::Archive;
        });
        check(!view.find(a) && view.find(c) && view.find(c)->archived,
              "discarded gone, archived findable");
    }

    // A policy that throws partway changes nothing.
    {
        EventHistory log;
        const auto first = *log.append(ms{10}, EventClass::Major);
        const auto second = *log.append(ms{20}, EventClass::Minor);
        const auto third = *log.append(ms{30}, EventClass::Major);
        int calls = 0;
        bool threw = false;
        try {
            log.apply([&](const EventRecord& e) {
                if (++calls == 3) throw std::runtime_error("policy failed");
                return e.id == first ? Retention::Discard : Retention::Archive;
            });
        } catch (const std::runtime_error&) { threw = true; }
        const auto after = log.records();
        check(threw && calls == 3 && after.size() == 3 && after[0].id == first &&
              after[1].id == second && after[2].id == third && !after[0].archived &&
              !after[1].archived && !after[2].archived, "throwing policy changes nothing");
        check(log.append(ms{40}, EventClass::Minor) == third + 1, "IDs unaffected by failure");
    }

    // Records appended by the policy survive and are not asked about.
    {
        EventHistory log;
        log.append(ms{10}, EventClass::Major);
        int calls = 0;
        log.apply([&](const EventRecord&) {
            ++calls;
            log.append(ms{5}, EventClass::Minor);
            return Retention::Discard;
        });
        const auto after = log.records();
        check(calls == 1 && after.size() == 1 && after[0].time == ms{5}, "append during apply");
    }
    return failures ? 1 : 0;
}
