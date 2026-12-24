#pragma once
#include <cstdint>
#include <optional>
#include <set>
#include "entity_identity.h"

namespace genesis {

// Identity and lifecycle only: no entity data. IDs are never reused.
class EntityRegistry {
public:
    EntityRegistry() = default;
    // Not assignable: an older value would move ID allocators backwards.
    EntityRegistry& operator=(const EntityRegistry&) = delete;
    EntityRegistry& operator=(EntityRegistry&&) = delete;

    // Returns nullopt only when the ID space is exhausted.
    // Allocation failure throws and consumes no ID.
    std::optional<EntityId> create();
    bool contains(EntityId id) const noexcept;
    bool remove(EntityId id) noexcept;

private:
    friend struct EntityRegistryTestAccess;
    friend class WorldSnapshot;
    friend class WorldState;
    EntityRegistry(const EntityRegistry&) = default;  // only as part of WorldState
    std::set<std::uint64_t> live_;
    std::uint64_t next_ = 1;  // 0 means exhausted
};

}  // namespace genesis
