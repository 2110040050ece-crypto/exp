#include "world_snapshot.h"
#include <set>

namespace genesis {

void WorldSnapshot::restoreTo(WorldState& world) const {
    const EntityRegistry& from = world_.ordinaryEntities();
    EntityRegistry& to = world.ordinaryEntities();
    std::set<std::uint64_t> live = from.live_;  // may throw before any change
    to.live_.swap(live);
    // 0 means exhausted, which is the furthest the allocator can be.
    if (to.next_ != 0 && (from.next_ == 0 || from.next_ > to.next_)) to.next_ = from.next_;
}

SnapshotController::SnapshotController(SimulationClock& clock, const WorldState& world,
                                       bool snapshotOnPause)
    : clock_(clock), world_(world), onPause_(snapshotOnPause) {
    clock_.setPauseListener([this] { if (onPause_) capture(); });
}

}  // namespace genesis
