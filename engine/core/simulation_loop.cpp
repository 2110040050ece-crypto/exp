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

    // Snapshot systems_ so callbacks remain valid even if a running system
    // registers another system and triggers vector reallocation.
    // Newly registered systems start on the next tick.
    const std::vector<UpdateCallback> snapshot = systems_;
    for (const auto& system : snapshot) {
        system(dt);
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
