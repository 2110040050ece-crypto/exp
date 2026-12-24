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

    // A single observer of pauses and loop ticks. It can only be removed by
    // whoever holds the token returned when it was attached.
    struct Observer {
        std::function<void()> paused;              // Running -> Paused only
        std::function<void(bool)> updateFinished;  // false if the tick threw
    };
    // Returns a nonzero token, or 0 if another observer is already attached.
    std::uint64_t attachObserver(Observer observer);
    bool detachObserver(std::uint64_t token) noexcept;

    // True while SimulationLoop is running the systems of a tick.
    bool updating() const noexcept { return updateDepth_ > 0; }
    // True once a tick has failed partway; the world may be half updated.
    bool updateFailed() const noexcept { return updateFailed_; }

    // The observer refers to its owner, so a clock cannot be copied.
    SimulationClock(const SimulationClock&) = delete;
    SimulationClock& operator=(const SimulationClock&) = delete;

    // Advances one step and returns the time that passed (zero if not running).
    // Systems should use this value, so variable steps can be added later.
    Duration tick();

    State state() const { return state_; }
    Duration elapsed() const { return elapsed_; }
    std::uint64_t tickCount() const { return ticks_; }

private:
    friend class SimulationLoop;
    void beginUpdate() noexcept { ++updateDepth_; }
    void endUpdate(bool completed);

    Observer observer_;
    std::uint64_t token_{0};  // 0 means no observer
    std::uint64_t lastToken_{0};
    unsigned updateDepth_{0};
    bool updateFailed_{false};
    Duration step_;
    Duration elapsed_{0};
    std::uint64_t ticks_{0};
    State state_{State::NotStarted};
};

}  // namespace genesis
