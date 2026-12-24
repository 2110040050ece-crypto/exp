#include <chrono>
#include <csignal>
#include <cstddef>
#include <iostream>
#include <utility>
#include "engine/core/simulation_clock.h"
#include "engine/core/simulation_loop.h"
#include "engine/world/world_state.h"

namespace {

volatile std::sig_atomic_t g_stopRequested = 0;

void handleStopSignal(int) {
    g_stopRequested = 1;
}

}  // namespace

int main() {
    std::signal(SIGINT, handleStopSignal);
    std::signal(SIGTERM, handleStopSignal);

    std::cout << "Project Genesis initialized (press Ctrl+C to stop).\n" << std::flush;

    genesis::WorldState world;  // the single universe
    const auto demoEntity = world.ordinaryEntities().create();
    genesis::SimulationClock clock;
    genesis::SimulationLoop loop(clock);

    std::size_t updateCount = 0;
    // Systems get WorldState by explicit capture; this one only reads it.
    loop.addSystem([&updateCount, demoEntity, &view = std::as_const(world)](
                       genesis::SimulationLoop::Duration dt) {
        ++updateCount;
        std::cout << "Tick update #" << updateCount
                  << " (dt_ms=" << dt.count() << " demo_entity_alive="
                  << (demoEntity && view.ordinaryEntities().contains(*demoEntity)) << ")\n" << std::flush;
    });

    constexpr auto kRealTimeInterval = std::chrono::milliseconds{1000};
    clock.start();
    const std::size_t executedTicks = loop.runContinuous(
        [] { return g_stopRequested != 0; },
        kRealTimeInterval);
    clock.stop();

    std::cout << "Simulation stopped: ticks=" << executedTicks
              << " updates=" << updateCount
              << " elapsed_ms=" << clock.elapsed().count() << '\n';
    return 0;
}
