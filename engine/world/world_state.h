#pragma once
#include <memory>
#include "entity_registry.h"
#include "event_history.h"

namespace genesis {

// The one simulated universe. Owns ordinary entity identity and
// the event records; each keeps its own rules.
// Must outlive any system that holds a reference to it.
class WorldState {
public:
    WorldState() = default;
    // Not assignable: an older value would move ID allocators backwards.
    WorldState& operator=(const WorldState&) = delete;
    WorldState& operator=(WorldState&&) = delete;

    EntityRegistry& ordinaryEntities() noexcept { return ordinaryEntities_; }
    const EntityRegistry& ordinaryEntities() const noexcept { return ordinaryEntities_; }
    EventHistory& events() noexcept { return events_; }
    const EventHistory& events() const noexcept { return events_; }

private:
    friend class WorldSnapshot;
    WorldState(const WorldState&) = default;  // only snapshots copy a world

    // Snapshot copies share this opaque token with their source world.
    // Independently constructed worlds always receive distinct identities.
    struct IdentityToken {};
    std::shared_ptr<const IdentityToken> identity_ =
        std::make_shared<const IdentityToken>();

    EntityRegistry ordinaryEntities_;
    EventHistory events_;
};

}  // namespace genesis
