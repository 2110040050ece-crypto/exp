#include "simulation_clock.h"
#include <stdexcept>

namespace genesis {

SimulationClock::SimulationClock(Duration step) : step_(step) {
    if (step <= Duration::zero()) {
        throw std::invalid_argument("timestep must be positive");
    }
}

void SimulationClock::start() {
    if (state_ == State::NotStarted) state_ = State::Running;
}

void SimulationClock::pause() {
    if (state_ != State::Running) return;
    state_ = State::Paused;
    if (onPause_) onPause_();
}

void SimulationClock::resume() {
    if (state_ == State::Paused) state_ = State::Running;
}

void SimulationClock::stop() { state_ = State::Stopped; }

SimulationClock::Duration SimulationClock::tick() {
    if (state_ != State::Running) return Duration::zero();
    elapsed_ += step_;
    ++ticks_;
    return step_;
}

}  // namespace genesis
