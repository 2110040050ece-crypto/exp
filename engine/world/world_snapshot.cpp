#include "world_snapshot.h"
#include <set>
#include <stdexcept>
#include <utility>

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
    token_ = clock_.attachObserver({[this] { if (onPause_) capture(); },
                                    [this](bool completed) { finishUpdate(completed); }});
    if (token_ == 0) throw std::logic_error("cannot attach a clock observer");
}

bool SnapshotController::capture() {
    if (clock_.updateFailed()) return false;
    if (clock_.updating()) {
        ++pending_;
    } else {
        take(1);
    }
    return true;
}

void SnapshotController::finishUpdate(bool completed) {
    const std::size_t requested = std::exchange(pending_, 0);
    if (!completed) return;
    take(requested);
}

void SnapshotController::take(std::size_t count) {
    std::size_t done = 0;
    try {
        for (; done < count; ++done) snapshots_.push_back(WorldSnapshot(world_, clock_));
    } catch (...) {
        missed_ += count - done;
        throw;
    }
}

std::size_t SnapshotController::applyRetention(const RetentionPolicy& keep) {
    if (!keep) throw std::invalid_argument("retention policy must not be empty");
    std::vector<WorldSnapshot> kept;
    for (const auto& snapshot : snapshots_) {
        if (keep(snapshot)) kept.push_back(snapshot);
    }
    const std::size_t removed = snapshots_.size() - kept.size();
    snapshots_.swap(kept);
    return removed;
}

}  // namespace genesis
