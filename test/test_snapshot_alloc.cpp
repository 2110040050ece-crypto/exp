// Separate executable: it replaces global operator new to fail on request.
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>
#include "../engine/core/simulation_loop.h"
#include "../engine/world/world_snapshot.h"

namespace {
bool g_failAlloc = false;
int g_failAfter = -1;  // if >= 0, allocations that succeed before one fails
void* allocate(std::size_t n) noexcept {
    if (g_failAfter >= 0 && g_failAfter-- == 0) return nullptr;
    return g_failAlloc ? nullptr : std::malloc(n ? n : 1);
}
void* allocateOrThrow(std::size_t n) {
    if (void* p = allocate(n)) return p;
    throw std::bad_alloc{};
}
}  // namespace

void* operator new(std::size_t n) { return allocateOrThrow(n); }
void* operator new[](std::size_t n) { return allocateOrThrow(n); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { return allocate(n); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { return allocate(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

int main() {
    using namespace genesis;
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        if (!ok) { std::cerr << "FAIL: " << what << '\n'; ++failures; }
    };
    WorldState world;
    world.ordinaryEntities().create();
    SimulationClock clock;
    SimulationLoop loop(clock);
    SnapshotController snapshots(clock, world, true);
    bool starve = true;
    loop.addSystem([&](SimulationLoop::Duration) {
        clock.pause();
        snapshots.capture();
        g_failAlloc = starve;  // fails only after all systems are done
    });
    clock.start();

    bool threw = false;
    try { loop.step(); } catch (const std::bad_alloc&) { threw = true; }
    g_failAlloc = false;
    check(threw, "capture failure is reported");
    check(!clock.updateFailed() && !clock.updating(), "tick not classed as failed");
    check(clock.tickCount() == 1, "tick completed");
    check(snapshots.missedCaptures() == 2 && snapshots.snapshots().empty(),
          "both lost requests counted");

    // Lost requests are not filled later from a different state.
    starve = false;
    clock.resume();
    check(loop.step() && snapshots.snapshots().size() == 2, "later captures work");

    // Capture outside a tick.
    clock.resume();
    threw = false;
    g_failAlloc = true;
    try { clock.pause(); } catch (const std::bad_alloc&) { threw = true; }
    g_failAlloc = false;
    check(threw && clock.state() == SimulationClock::State::Paused &&
          snapshots.missedCaptures() == 3 && !clock.updateFailed(), "immediate failure");

    // A system failure is a different case.
    loop.addSystem([](SimulationLoop::Duration) { throw std::runtime_error("system"); });
    clock.resume();
    try { loop.step(); } catch (const std::runtime_error&) {}
    check(clock.updateFailed() && snapshots.missedCaptures() == 3, "system failure");

    // A restore that runs out of memory at any point changes neither subsystem.
    {
        using ms = std::chrono::milliseconds;
        SimulationClock c;
        WorldState w;
        SnapshotController s(c, w);
        const auto captured = *w.ordinaryEntities().create();
        w.events().append(ms{10}, EventClass::Major);
        w.events().append(ms{20}, EventClass::Minor);
        s.capture();
        w.ordinaryEntities().remove(captured);
        const auto current = *w.ordinaryEntities().create();
        w.events().apply([](const EventRecord&) { return Retention::Discard; });
        const auto kept = *w.events().append(ms{30}, EventClass::Minor);

        int failedAt = 0;
        for (;; ++failedAt) {
            bool failed = false;
            g_failAfter = failedAt;
            try { s.snapshots().back().restoreTo(w); } catch (const std::bad_alloc&) { failed = true; }
            g_failAfter = -1;
            if (!failed) break;
            const auto r = w.events().records();
            check(w.ordinaryEntities().contains(current) &&
                  !w.ordinaryEntities().contains(captured) &&
                  r.size() == 1 && r[0].id == kept, "failed restore leaves world unchanged");
        }
        check(failedAt >= 3, "failures reached the entity and event copies");
        check(w.ordinaryEntities().contains(captured) && w.events().records().size() == 2,
              "restore succeeds once memory is available");
    }
    return failures ? 1 : 0;
}
