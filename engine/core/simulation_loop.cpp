#include "simulation_loop.h"
#include <chrono>
#include <stdexcept>
#include <thread>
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

    clock_.beginUpdate();
    try {
        // Snapshot systems_ so callbacks remain valid even if a running system
        // registers another system and triggers vector reallocation.
        // Newly registered systems start on the next tick.
        const std::vector<UpdateCallback> snapshot = systems_;
        for (const auto& system : snapshot) {
            system(dt);
        }
    } catch (...) {
        clock_.endUpdate(false);
        throw;
    }
    clock_.endUpdate(true);
    return true;
}

std::size_t SimulationLoop::run(std::size_t maxTicks) {
    std::size_t executed = 0;
    while (executed < maxTicks && step()) {
        ++executed;
    }
    return executed;
}

std::size_t SimulationLoop::runContinuous(
    const std::function<bool()>& shouldStop,
    Duration realTimeInterval) {
    if (!shouldStop) {
        throw std::invalid_argument("stop predicate must not be empty");
    }
    if (realTimeInterval < Duration::zero()) {
        throw std::invalid_argument("real-time interval must not be negative");
    }

    std::size_t executed = 0;
    auto nextTickTime = std::chrono::steady_clock::now();

    while (clock_.state() != SimulationClock::State::Stopped &&
           clock_.state() != SimulationClock::State::NotStarted) {
        if (shouldStop()) {
            break;
        }

        const auto state = clock_.state();
        if (state == SimulationClock::State::Stopped ||
            state == SimulationClock::State::NotStarted) {
            break;
        }

        if (state == SimulationClock::State::Running) {
            if (step()) {
                ++executed;
            }
        } else if (realTimeInterval == Duration::zero()) {
            // Paused without a pacing interval: exit instead of busy-waiting.
            break;
        }

        if (clock_.state() == SimulationClock::State::Stopped) {
            break;
        }

        if (realTimeInterval > Duration::zero()) {
            nextTickTime += realTimeInterval;
            const auto now = std::chrono::steady_clock::now();
            if (nextTickTime > now) {
                std::this_thread::sleep_until(nextTickTime);
            } else {
                // Fell behind wall-clock schedule: resync instead of bursting.
                nextTickTime = now;
            }
        }
    }

    return executed;
}

}  // namespace genesis
