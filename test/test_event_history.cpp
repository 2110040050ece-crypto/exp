#include <iostream>
#include "../engine/world/event_history.h"

int main() {
    using namespace genesis;
    using ms = std::chrono::milliseconds;
    EventHistory h;
    const auto late = h.append(ms{20}, EventClass::Major);
    const auto early = h.append(ms{10}, EventClass::Minor);
    auto r = h.records();
    bool ok = r.size() == 2 && r[0].id == early && r[1].id == late &&
              r[0].category == EventClass::Minor && r[1].category == EventClass::Major;
    h.apply([](const EventRecord& e) {
        return e.category == EventClass::Minor ? Retention::Discard : Retention::Archive;
    });
    r = h.records();
    ok = ok && r.size() == 1 && r[0].id == late && r[0].archived &&
         h.append(ms{30}, EventClass::Minor) == 3;
    if (!ok) std::cerr << "FAIL: event history\n";
    return ok ? 0 : 1;
}
