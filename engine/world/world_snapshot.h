#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
#include "../core/simulation_clock.h"
#include "world_state.h"

namespace genesis {

// Frozen in-memory copy of all WorldState data at one simulation point.
class WorldSnapshot {
public:
    static constexpr std::uint32_t kVersion = 1;

    // Copies share the captured state, which never changes. No move operations
    // are declared, so a moved-from snapshot stays valid.
    WorldSnapshot(const WorldSnapshot&) = default;
    WorldSnapshot& operator=(const WorldSnapshot&) = default;

    // Replaces the live entities and event records, including archived status,
    // with the captured ones: the event timeline rolls back to the capture, and
    // later events are removed. Neither ID allocator moves backwards, so issued
    // IDs are not reused. The clock is untouched. If copying throws, the world
    // is unchanged. Throws std::invalid_argument before mutation if world is not
    // the exact WorldState instance from which this snapshot was captured.
    void restoreTo(WorldState& world) const;

    std::uint32_t version() const noexcept { return version_; }
    const WorldState& world() const noexcept { return *world_; }
    std::chrono::milliseconds elapsed() const noexcept { return elapsed_; }
    std::uint64_t tick() const noexcept { return tick_; }

private:
    // Only the controller creates snapshots, so none can skip its checks.
    friend class SnapshotController;
    WorldSnapshot(const WorldState& world, const SimulationClock& clock)
        : world_(new WorldState(world)), elapsed_(clock.elapsed()), tick_(clock.tickCount()) {}

    std::uint32_t version_ = kVersion;
    std::shared_ptr<const WorldState> world_;
    std::chrono::milliseconds elapsed_;
    std::uint64_t tick_;
};

// Holds snapshots. The clock and world must outlive it. Snapshots are only
// taken between ticks: a request made during a SimulationLoop tick is filled
// after all its systems finish. After a failed tick nothing more is captured.
class SnapshotController {
public:
    // Returns true to keep a snapshot.
    using RetentionPolicy = std::function<bool(const WorldSnapshot&)>;

    // Throws std::logic_error if the clock cannot accept an observer.
    SnapshotController(SimulationClock& clock, const WorldState& world,
                       bool snapshotOnPause = false);
    // A temporary world would be destroyed while the controller still used it.
    SnapshotController(SimulationClock&, const WorldState&&, bool = false) = delete;
    ~SnapshotController() { clock_.detachObserver(token_); }
    SnapshotController(const SnapshotController&) = delete;
    SnapshotController& operator=(const SnapshotController&) = delete;

    // Captures now, or at the end of the current tick. Returns false if a tick
    // has already failed. During a tick, true only means the request was
    // accepted: if a system then throws, it is intentionally discarded.
    bool capture();
    void setSnapshotOnPause(bool enabled) noexcept { onPause_ = enabled; }
    const std::vector<WorldSnapshot>& snapshots() const noexcept { return snapshots_; }

    // Counts only requests lost because building or storing the snapshot threw
    // (in practice, allocation failure). Requests discarded because a system
    // failed the tick are not counted; see SimulationClock::updateFailed().
    // The exception still
    // propagates, even out of step() after a tick that completed; the clock does
    // not count that as a failed tick. Lost requests are not retried, since the
    // state may have changed since.
    std::size_t missedCaptures() const noexcept { return missed_; }

    // Removes what the policy rejects and returns how many. Never runs on its own.
    // The policy is asked about the snapshots held when the call starts and may
    // use this controller; snapshots it captures are kept. If it throws, this
    // call removes nothing.
    std::size_t applyRetention(const RetentionPolicy& keep);

private:
    void finishUpdate(bool completed);
    void take(std::size_t count);

    SimulationClock& clock_;
    const WorldState& world_;
    bool onPause_;
    std::size_t pending_ = 0;
    std::size_t missed_ = 0;
    std::uint64_t token_ = 0;
    std::vector<WorldSnapshot> snapshots_;
};

}  // namespace genesis
