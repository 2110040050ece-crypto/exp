#include "simulation_loop.h"
#include <stdexcept>
#include <utility>

namespace genesis {

SimulationLoop::SimulationLoop(SimulationClock& clock) : clock_(clock) {}

void SimulationLoop::addSystem(UpdateCallback system) {
    if (!system) {
        throw std::invalid_argument("system callback must not be empty");
    }
    systems_.push_back(std::move(system));
}

bool SimulationLoop::step() {
    const Duration dt = clock_.tick();
    if (dt <= Duration::zero()) {
        return false;
    }

    // Index-based snapshot avoids iterator invalidation if a system
    // registers another system during a tick; new systems start next tick.
    const std::size_t count = systems_.size();
    for (std::size_t i = 0; i < count; ++i) {
        systems_[i](dt);
    }
    return true;
}

std::size_t SimulationLoop::run(std::size_t maxTicks) {
    std::size_t executed = 0;
    while (executed < maxTicks && step()) {
        ++executed;
    }
    return executed;
}

}  // namespace genesis
