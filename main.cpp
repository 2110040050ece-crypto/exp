#include <cstddef>
#include <iostream>
#include "engine/core/simulation_clock.h"
#include "engine/core/simulation_loop.h"

int main() {
    std::cout << "Project Genesis initialized.\n";

    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);

    // No simulation systems are registered yet; run a bounded initial tick
    // so the entry point executes cleanly until full scheduling is added.
    constexpr std::size_t kInitialTicks = 1;
    clock.start();
    const std::size_t executedTicks = loop.run(kInitialTicks);
    clock.stop();

    std::cout << "Simulation stopped: ticks=" << executedTicks
              << " elapsed_ms=" << clock.elapsed().count() << '\n';
    return 0;
}
