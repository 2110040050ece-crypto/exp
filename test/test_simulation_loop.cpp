#include <chrono>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "../engine/core/simulation_clock.h"
#include "../engine/core/simulation_loop.h"

namespace {

int g_failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++g_failures;
    }
}

void testEmptyCallbackRejected() {
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);
    bool threw = false;
    try {
        loop.addSystem({});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    check(threw, "empty system callback should throw std::invalid_argument");
    check(loop.systemCount() == 0, "systemCount stays 0 after rejected callback");
}

void testStepRespectsClockState() {
    genesis::SimulationClock clock(std::chrono::milliseconds{250});
    genesis::SimulationLoop loop(clock);

    std::size_t calls = 0;
    genesis::SimulationClock::Duration totalDt{0};
    loop.addSystem([&](genesis::SimulationLoop::Duration dt) {
        ++calls;
        totalDt += dt;
    });

    // NotStarted
    check(!loop.step(), "step() returns false before start");
    check(calls == 0, "system not called before start");

    // Running
    clock.start();
    check(loop.step(), "step() returns true while running");
    check(calls == 1, "system called once after 1 tick");
    check(totalDt == std::chrono::milliseconds{250}, "system received clock step duration");

    // Paused
    clock.pause();
    check(!loop.step(), "step() returns false while paused");
    check(calls == 1, "system not called while paused");

    // Resumed
    clock.resume();
    check(loop.step(), "step() returns true after resume");
    check(calls == 2, "system called after resume");
    check(totalDt == std::chrono::milliseconds{500}, "accumulated dt matches 2 ticks");

    // Stopped
    clock.stop();
    check(!loop.step(), "step() returns false after stop");
    check(calls == 2, "system not called after stop");
}

void testSystemExecutionOrder() {
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);
    std::vector<std::string> order;

    loop.addSystem([&](genesis::SimulationLoop::Duration) { order.push_back("first"); });
    loop.addSystem([&](genesis::SimulationLoop::Duration) { order.push_back("second"); });
    loop.addSystem([&](genesis::SimulationLoop::Duration) { order.push_back("third"); });

    clock.start();
    check(loop.systemCount() == 3, "systemCount matches registered systems");
    check(loop.step(), "ordered step succeeds");
    check(order.size() == 3 && order[0] == "first" && order[1] == "second" && order[2] == "third",
          "systems execute in registration order");
}

void testRunBoundedAndEarlyStop() {
    genesis::SimulationClock clock(std::chrono::milliseconds{100});
    genesis::SimulationLoop loop(clock);
    std::size_t calls = 0;

    loop.addSystem([&](genesis::SimulationLoop::Duration) { ++calls; });

    // Before start
    check(loop.run(5) == 0, "run() returns 0 before start");
    check(calls == 0, "run() does not call systems before start");

    clock.start();
    check(loop.run(0) == 0, "run(0) executes 0 ticks");
    check(clock.tickCount() == 0, "run(0) does not advance clock");

    check(loop.run(4) == 4, "run(4) executes exactly 4 ticks");
    check(clock.tickCount() == 4, "clock tickCount is 4");
    check(clock.elapsed() == std::chrono::milliseconds{400}, "clock elapsed is 400ms");
    check(calls == 4, "system called 4 times");

    // Pause mid-run from inside a system
    std::size_t ticksSinceStart = 0;
    loop.addSystem([&](genesis::SimulationLoop::Duration) {
        ++ticksSinceStart;
        if (ticksSinceStart == 2) {
            clock.pause();
        }
    });
    check(loop.run(10) == 2, "run() stops early when system pauses clock");
    check(clock.tickCount() == 6, "clock tickCount stopped at 6");
    check(calls == 6, "first system ran on both ticks before pause took effect");

    // Resume and stop mid-run
    clock.resume();
    loop.addSystem([&](genesis::SimulationLoop::Duration) { clock.stop(); });
    check(loop.run(10) == 1, "run() stops early when system stops clock");
    check(clock.tickCount() == 7, "clock tickCount stopped at 7");
    check(loop.run(5) == 0, "run() returns 0 after stop");
}

void testAddSystemDuringTickStartsNextTick() {
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);
    std::size_t addedCalls = 0;
    bool registered = false;

    loop.addSystem([&](genesis::SimulationLoop::Duration) {
        if (!registered) {
            registered = true;
            loop.addSystem([&](genesis::SimulationLoop::Duration) { ++addedCalls; });
        }
    });

    clock.start();
    check(loop.step(), "first step succeeds when adding a system");
    check(loop.systemCount() == 2, "new system is registered");
    check(addedCalls == 0, "newly added system does not run mid-tick");

    check(loop.step(), "second step succeeds");
    check(addedCalls == 1, "newly added system runs starting next tick");
}

void testAddSystemDuringExecutionTriggersReallocationSafely() {
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);
    constexpr std::size_t kSystemsToAdd = 32;

    std::size_t spawnedCalls = 0;
    std::size_t originalCalls = 0;
    int markerAfterRealloc = 0;
    bool registered = false;

    // Captures a value inline (marker) and reads it after forcing vector
    // reallocation from inside this executing callback. Without snapshotting
    // systems_, reallocating the vector would destroy the active callback object.
    loop.addSystem([&, marker = 42](genesis::SimulationLoop::Duration) {
        ++originalCalls;
        if (!registered) {
            registered = true;
            for (std::size_t i = 0; i < kSystemsToAdd; ++i) {
                loop.addSystem([&](genesis::SimulationLoop::Duration) { ++spawnedCalls; });
            }
        }
        markerAfterRealloc = marker;
    });

    clock.start();
    check(loop.step(), "step succeeds while callback triggers reallocation");
    check(markerAfterRealloc == 42, "captured state remains valid after reallocation");
    check(originalCalls == 1, "original system ran once on tick 1");
    check(loop.systemCount() == 1 + kSystemsToAdd, "all newly registered systems recorded");
    check(spawnedCalls == 0, "newly registered systems do not run during tick 1");

    check(loop.step(), "next step runs original and newly registered systems");
    check(originalCalls == 2, "original system ran on tick 2");
    check(spawnedCalls == kSystemsToAdd, "all newly registered systems ran once on tick 2");
}

void testRunContinuousValidation() {
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);

    bool threwEmpty = false;
    try {
        loop.runContinuous({});
    } catch (const std::invalid_argument&) {
        threwEmpty = true;
    }
    check(threwEmpty, "runContinuous rejects empty stop predicate");

    bool threwNegative = false;
    try {
        loop.runContinuous([] { return true; }, std::chrono::milliseconds{-1});
    } catch (const std::invalid_argument&) {
        threwNegative = true;
    }
    check(threwNegative, "runContinuous rejects negative real-time interval");
}

void testRunContinuousNotStartedAndStopped() {
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);
    std::size_t systemCalls = 0;
    std::size_t predicateCalls = 0;

    loop.addSystem([&](genesis::SimulationLoop::Duration) { ++systemCalls; });
    auto shouldStop = [&] {
        ++predicateCalls;
        return false;
    };

    check(loop.runContinuous(shouldStop) == 0, "runContinuous returns 0 before start");
    check(systemCalls == 0, "no system calls before start");
    check(predicateCalls == 0, "stop predicate not polled before start");

    clock.stop();
    check(loop.runContinuous(shouldStop) == 0, "runContinuous returns 0 after stop");
    check(systemCalls == 0, "no system calls after stop");
    check(predicateCalls == 0, "stop predicate not polled after stop");
}

void testRunContinuousStopsViaPredicate() {
    genesis::SimulationClock clock(std::chrono::milliseconds{250});
    genesis::SimulationLoop loop(clock);
    std::size_t calls = 0;

    loop.addSystem([&](genesis::SimulationLoop::Duration) { ++calls; });

    clock.start();
    const std::size_t executed = loop.runContinuous([&] { return calls >= 5; });
    check(executed == 5, "runContinuous executes until stop predicate turns true");
    check(calls == 5, "system called 5 times");
    check(clock.tickCount() == 5, "clock tickCount is 5");
    check(clock.elapsed() == std::chrono::milliseconds{1250}, "clock elapsed is 1250ms");
    check(clock.state() == genesis::SimulationClock::State::Running,
          "predicate exit does not force-stop the clock");
}

void testRunContinuousPauseAndStopUnpaced() {
    // Pause mid-run without real-time pacing exits instead of busy-waiting.
    {
        genesis::SimulationClock clock;
        genesis::SimulationLoop loop(clock);
        std::size_t calls = 0;
        loop.addSystem([&](genesis::SimulationLoop::Duration) {
            ++calls;
            if (calls == 2) {
                clock.pause();
            }
        });

        clock.start();
        const std::size_t executed = loop.runContinuous([] { return false; });
        check(executed == 2, "unpaced runContinuous exits cleanly when paused");
        check(calls == 2, "system stopped advancing after pause");
        check(clock.state() == genesis::SimulationClock::State::Paused,
              "clock remains paused");
    }

    // Stop from inside a system exits immediately.
    {
        genesis::SimulationClock clock;
        genesis::SimulationLoop loop(clock);
        std::size_t calls = 0;
        loop.addSystem([&](genesis::SimulationLoop::Duration) {
            ++calls;
            if (calls == 3) {
                clock.stop();
            }
        });

        clock.start();
        const std::size_t executed = loop.runContinuous([] { return false; });
        check(executed == 3, "runContinuous exits immediately when system stops clock");
        check(clock.tickCount() == 3, "clock stopped at 3 ticks");
    }

    // Stop predicate itself stopping the clock prevents an extra tick.
    {
        genesis::SimulationClock clock;
        genesis::SimulationLoop loop(clock);
        std::size_t calls = 0;
        loop.addSystem([&](genesis::SimulationLoop::Duration) { ++calls; });

        clock.start();
        const std::size_t executed = loop.runContinuous([&] {
            if (calls == 2) {
                clock.stop();
            }
            return false;
        });
        check(executed == 2, "runContinuous exits when predicate stops clock");
        check(clock.tickCount() == 2, "no extra tick after predicate stops clock");
    }
}

void testRunContinuousPacedPauseResumeAndDecoupledTimestep() {
    // Simulation timestep (500ms) is deliberately larger than wall-clock
    // pacing interval (15ms) to verify they remain independent.
    genesis::SimulationClock clock(std::chrono::milliseconds{500});
    genesis::SimulationLoop loop(clock);
    std::size_t calls = 0;
    std::size_t pausedPolls = 0;

    loop.addSystem([&](genesis::SimulationLoop::Duration) {
        ++calls;
        if (calls == 2) {
            clock.pause();
        }
    });

    clock.start();
    const auto wallStart = std::chrono::steady_clock::now();
    const std::size_t executed = loop.runContinuous(
        [&] {
            if (clock.state() == genesis::SimulationClock::State::Paused) {
                ++pausedPolls;
                if (pausedPolls >= 2) {
                    clock.resume();
                }
            }
            return calls >= 4;
        },
        std::chrono::milliseconds{15});
    const auto wallElapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - wallStart);

    check(executed == 4, "paced runContinuous resumes and completes 4 ticks");
    check(pausedPolls == 2, "paused state was observed across paced waits");
    check(clock.elapsed() == std::chrono::milliseconds{2000},
          "simulation elapsed time follows clock timestep, not wall interval");
    check(wallElapsed >= std::chrono::milliseconds{45},
          "paced runContinuous sleeps between iterations instead of spinning");
}

}  // namespace

int main() {
    testEmptyCallbackRejected();
    testStepRespectsClockState();
    testSystemExecutionOrder();
    testRunBoundedAndEarlyStop();
    testAddSystemDuringTickStartsNextTick();
    testAddSystemDuringExecutionTriggersReallocationSafely();
    testRunContinuousValidation();
    testRunContinuousNotStartedAndStopped();
    testRunContinuousStopsViaPredicate();
    testRunContinuousPauseAndStopUnpaced();
    testRunContinuousPacedPauseResumeAndDecoupledTimestep();

    if (g_failures > 0) {
        std::cerr << g_failures << " check(s) failed.\n";
        return 1;
    }

    std::cout << "All SimulationLoop checks passed!\n";
    return 0;
}
