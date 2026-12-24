#include "entity_registry.h"

namespace genesis {

std::optional<EntityId> EntityRegistry::create() {
    if (next_ == 0) return std::nullopt;
    live_.insert(next_);  // may throw; next_ is still unchanged
    return EntityId{next_++};
}

bool EntityRegistry::contains(EntityId id) const noexcept {
    return live_.find(id.value()) != live_.end();
}

bool EntityRegistry::remove(EntityId id) noexcept {
    const auto it = live_.find(id.value());
    if (it == live_.end()) return false;
    live_.erase(it);
    return true;
}

}  // namespace genesis
