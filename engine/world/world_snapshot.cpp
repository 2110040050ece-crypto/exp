#include "world_snapshot.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace genesis {

namespace {

// 0 means exhausted, which is the furthest an allocator can be.
void advanceTo(std::uint64_t& next, std::uint64_t captured) noexcept {
    if (next != 0 && (captured == 0 || captured > next)) next = captured;
}

}  // namespace

void WorldSnapshot::restoreTo(WorldState& world) const {
    // A snapshot is bound to the exact WorldState instance that created it.
    // Check before copying or mutating anything, so rejection is side-effect-free.
    if (world.identity_ != world_->identity_) {
        throw std::invalid_argument("snapshot belongs to a different world");
    }

    const EntityRegistry& fromEntities = world_->ordinaryEntities();
    const EventHistory& fromEvents = world_->events();
    EntityRegistry& entities = world.ordinaryEntities();
    EventHistory& events = world.events();

    // Both copies may throw, so make them before changing anything.
    auto live = fromEntities.live_;
    auto records = fromEvents.records_;
    entities.live_.swap(live);
    events.records_.swap(records);
    advanceTo(entities.next_, fromEntities.next_);
    advanceTo(events.nextId_, fromEvents.nextId_);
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
    // Ask about a copy: the policy may change snapshots_ while it runs.
    const std::vector<WorldSnapshot> asked = snapshots_;
    std::vector<const WorldState*> rejected;
    for (const auto& snapshot : asked) {
        if (!keep(snapshot)) rejected.push_back(snapshot.world_.get());
    }
    // Nothing below can throw. Each capture has its own state, which identifies it.
    return std::erase_if(snapshots_, [&](const WorldSnapshot& snapshot) {
        return std::find(rejected.begin(), rejected.end(), snapshot.world_.get()) !=
               rejected.end();
    });
}

}  // namespace genesis
