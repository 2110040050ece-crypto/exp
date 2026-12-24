#include <iostream>
#include <optional>
#include <utility>
#include "../engine/core/simulation_loop.h"
#include "../engine/world/world_state.h"

template <class T> concept CanMutate = requires(T& w) { w.ordinaryEntities().create(); };
static_assert(CanMutate<genesis::WorldState>);
static_assert(!CanMutate<const genesis::WorldState>);
template <class T> concept CanRemove = requires(T& w) {
    w.ordinaryEntities().remove(genesis::EntityId{});
};
static_assert(CanRemove<genesis::WorldState>);
static_assert(!CanRemove<const genesis::WorldState>);

int main() {
    genesis::WorldState world;
    const auto id = world.ordinaryEntities().create();
    const bool ok = id && std::as_const(world).ordinaryEntities().contains(*id) &&
                    &world.ordinaryEntities() == &world.ordinaryEntities();
    // Systems registered on the loop reach WorldState through explicit capture.
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);
    std::optional<genesis::EntityId> spawned;
    bool seen = false;
    loop.addSystem([&world, &spawned](genesis::SimulationLoop::Duration) {
        spawned = world.ordinaryEntities().create();
    });
    loop.addSystem([&view = std::as_const(world), &spawned, &seen](
                       genesis::SimulationLoop::Duration) {
        seen = spawned && view.ordinaryEntities().contains(*spawned);
    });
    clock.start();
    const bool systemsOk = loop.run(1) == 1 && seen;

    if (!ok) std::cerr << "FAIL: WorldState ownership/access\n";
    if (!systemsOk) std::cerr << "FAIL: system access to WorldState\n";
    return ok && systemsOk ? 0 : 1;
}
