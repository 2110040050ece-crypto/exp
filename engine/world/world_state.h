#pragma once
#include "entity_registry.h"

namespace genesis {

// The one simulated universe. Owns ordinary entity identity only.
// Must outlive any system that holds a reference to it.
class WorldState {
public:
    EntityRegistry& ordinaryEntities() noexcept { return ordinaryEntities_; }
    const EntityRegistry& ordinaryEntities() const noexcept { return ordinaryEntities_; }

private:
    EntityRegistry ordinaryEntities_;
};

}  // namespace genesis
