#include <iostream>
#include "engine/core/simulation_clock.h"

int main() {
    std::cout << "Project Genesis initialized!\n";

    genesis::SimulationClock clock;
    auto report = [&](const char* label) {
        std::cout << label << ": ticks=" << clock.tickCount()
                  << " elapsed_ms=" << clock.elapsed().count() << '\n';
    };

    clock.tick();   report("before start");   // expect 0
    clock.start();
    clock.tick();
    clock.tick();   report("running");        // expect 2
    clock.pause();
    clock.tick();   report("paused");         // expect 2
    clock.resume();
    clock.tick();   report("resumed");        // expect 3
    clock.stop();
    clock.start();
    clock.tick();   report("stopped");        // expect 3
}
