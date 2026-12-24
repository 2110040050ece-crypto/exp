#include <iostream>
#include <limits>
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
    return ok ? 0 : 1;
}
