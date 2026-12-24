#pragma once
#include <chrono>
#include <cstdint>
#include <functional>
#include <utility>

namespace genesis {

class SimulationClock {
public:
    // Integer milliseconds: no floating-point drift.
    using Duration = std::chrono::milliseconds;
    enum class State { NotStarted, Running, Paused, Stopped };

    explicit SimulationClock(Duration step = std::chrono::seconds{1});

    void start();
    void pause();
    void resume();
    void stop();  // final: a stopped clock cannot restart

    // Called on each Running -> Paused transition only. Empty clears it.
    void setPauseListener(std::function<void()> listener) { onPause_ = std::move(listener); }

    // Advances one step and returns the time that passed (zero if not running).
    // Systems should use this value, so variable steps can be added later.
    Duration tick();

    State state() const { return state_; }
    Duration elapsed() const { return elapsed_; }
    std::uint64_t tickCount() const { return ticks_; }

private:
    std::function<void()> onPause_;
    Duration step_;
    Duration elapsed_{0};
    std::uint64_t ticks_{0};
    State state_{State::NotStarted};
};

}  // namespace genesis
