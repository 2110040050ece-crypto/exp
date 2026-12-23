#include <cstddef>
#include <iostream>
#include "engine/core/simulation_clock.h"
#include "engine/core/simulation_loop.h"

int main() {
    std::cout << "Project Genesis initialized.\n";

    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);

    std::size_t updateCount = 0;
    loop.addSystem([&](genesis::SimulationLoop::Duration dt) {
        ++updateCount;
        std::cout << "Tick update #" << updateCount
                  << " (dt_ms=" << dt.count() << ")\n";
    });

    constexpr std::size_t kTicksToRun = 3;
    clock.start();
    const std::size_t executedTicks = loop.run(kTicksToRun);
    clock.stop();

    std::cout << "Simulation stopped: ticks=" << executedTicks
              << " updates=" << updateCount
              << " elapsed_ms=" << clock.elapsed().count() << '\n';
    return 0;
}
