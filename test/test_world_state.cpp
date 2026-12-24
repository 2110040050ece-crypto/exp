#include <iostream>
#include <utility>
#include "../engine/world/world_state.h"

template <class T> concept CanMutate = requires(T& w) { w.ordinaryEntities().create(); };
static_assert(CanMutate<genesis::WorldState>);
static_assert(!CanMutate<const genesis::WorldState>);

int main() {
    genesis::WorldState world;
    const auto id = world.ordinaryEntities().create();
    const bool ok = id && std::as_const(world).ordinaryEntities().contains(*id) &&
                    &world.ordinaryEntities() == &world.ordinaryEntities();
    if (!ok) std::cerr << "FAIL: WorldState ownership/access\n";
    return ok ? 0 : 1;
}
