#include "simulation_clock.h"
#include <limits>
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
    if (observer_.paused) observer_.paused();
}

std::uint64_t SimulationClock::attachObserver(Observer observer) {
    if (token_ != 0 || lastToken_ == std::numeric_limits<std::uint64_t>::max()) return 0;
    observer_ = std::move(observer);
    token_ = ++lastToken_;
    return token_;
}

bool SimulationClock::detachObserver(std::uint64_t token) noexcept {
    if (token == 0 || token != token_) return false;
    observer_.paused = nullptr;
    observer_.updateFinished = nullptr;
    token_ = 0;
    return true;
}

void SimulationClock::endUpdate(bool completed) {
    if (!completed) updateFailed_ = true;
    if (--updateDepth_ == 0 && observer_.updateFinished) {
        observer_.updateFinished(!updateFailed_);
    }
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
