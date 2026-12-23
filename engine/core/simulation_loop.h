#pragma once
#include <cstddef>
#include <functional>
#include <vector>
#include "simulation_clock.h"

namespace genesis {

class SimulationLoop {
public:
    using Duration = SimulationClock::Duration;
    using UpdateCallback = std::function<void(Duration)>;

    explicit SimulationLoop(SimulationClock& clock);

    // Registers a callback to invoke on each tick in registration order.
    void addSystem(UpdateCallback system);

    // Advances the clock by one tick and updates all registered systems
    // if the clock advanced (dt > 0). Returns true when a tick executed.
    bool step();

    // Repeatedly calls step() up to maxTicks times, stopping early if the
    // clock does not advance (NotStarted, Paused, or Stopped).
    // Returns the number of ticks executed.
    std::size_t run(std::size_t maxTicks);

    // Continuously advances the simulation until shouldStop() returns true,
    // the clock is Stopped or NotStarted, or the clock is Paused with a zero
    // real-time interval (to avoid busy-waiting).
    // realTimeInterval paces iterations with steady_clock independently of
    // SimulationClock's simulation timestep. Returns the number of ticks executed.
    std::size_t runContinuous(const std::function<bool()>& shouldStop,
                              Duration realTimeInterval = Duration::zero());

    std::size_t systemCount() const { return systems_.size(); }

private:
    SimulationClock& clock_;
    std::vector<UpdateCallback> systems_;
};

}  // namespace genesis
