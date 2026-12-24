#pragma once
#include "entity_registry.h"
#include "event_history.h"

namespace genesis {

// The one simulated universe. Owns ordinary entity identity and
// the event records; each keeps its own rules.
// Must outlive any system that holds a reference to it.
class WorldState {
public:
    EntityRegistry& ordinaryEntities() noexcept { return ordinaryEntities_; }
    const EntityRegistry& ordinaryEntities() const noexcept { return ordinaryEntities_; }
    EventHistory& events() noexcept { return events_; }
    const EventHistory& events() const noexcept { return events_; }

private:
    EntityRegistry ordinaryEntities_;
    EventHistory events_;
};

}  // namespace genesis
