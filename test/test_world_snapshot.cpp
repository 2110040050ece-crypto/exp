#include <iostream>
#include "../engine/core/simulation_loop.h"
#include "../engine/world/world_snapshot.h"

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
    return failures ? 1 : 0;
}
