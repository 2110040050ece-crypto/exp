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

}  // namespace

int main() {
    testEmptyCallbackRejected();
    testStepRespectsClockState();
    testSystemExecutionOrder();
    testRunBoundedAndEarlyStop();
    testAddSystemDuringTickStartsNextTick();

    if (g_failures > 0) {
        std::cerr << g_failures << " check(s) failed.\n";
        return 1;
    }

    std::cout << "All SimulationLoop checks passed!\n";
    return 0;
}
