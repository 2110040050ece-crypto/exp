#pragma once
#include <chrono>
#include <cstdint>
#include <vector>
#include "../core/simulation_clock.h"
#include "world_state.h"

namespace genesis {

// Frozen in-memory copy of all WorldState data at one simulation point.
class WorldSnapshot {
public:
    static constexpr std::uint32_t kVersion = 1;

    WorldSnapshot(const WorldState& world, const SimulationClock& clock)
        : world_(world), elapsed_(clock.elapsed()), tick_(clock.tickCount()) {}

    // Restores the live entities. The ID allocator never moves backwards,
    // so IDs issued after the capture are not reused. The clock is untouched.
    void restoreTo(WorldState& world) const;

    const WorldState& world() const noexcept { return world_; }
    std::chrono::milliseconds elapsed() const noexcept { return elapsed_; }
    std::uint64_t tick() const noexcept { return tick_; }

private:
    WorldState world_;
    std::chrono::milliseconds elapsed_;
    std::uint64_t tick_;
};

// Holds snapshots, with no retention limit. The clock and world must outlive it.
// Uses the clock's single pause listener.
class SnapshotController {
public:
    SnapshotController(SimulationClock& clock, const WorldState& world,
                       bool snapshotOnPause = false);
    ~SnapshotController() { clock_.setPauseListener({}); }
    SnapshotController(const SnapshotController&) = delete;
    SnapshotController& operator=(const SnapshotController&) = delete;

    void capture() { snapshots_.emplace_back(world_, clock_); }
    void setSnapshotOnPause(bool enabled) noexcept { onPause_ = enabled; }
    const std::vector<WorldSnapshot>& snapshots() const noexcept { return snapshots_; }

private:
    SimulationClock& clock_;
    const WorldState& world_;
    bool onPause_;
    std::vector<WorldSnapshot> snapshots_;
};

}  // namespace genesis
