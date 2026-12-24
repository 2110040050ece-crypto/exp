cmake_minimum_required(VERSION 3.20)
project(ProjectGenesis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(genesis
    main.cpp
    engine/core/simulation_clock.cpp
    engine/core/simulation_loop.cpp
    engine/world/entity_registry.cpp
    engine/world/event_history.cpp
)

enable_testing()
add_executable(test_simulation_loop
    test/test_simulation_loop.cpp
    engine/core/simulation_clock.cpp
    engine/core/simulation_loop.cpp
)
add_test(NAME simulation_loop COMMAND test_simulation_loop)

add_executable(test_entity_registry test/test_entity_registry.cpp engine/world/entity_registry.cpp)
add_test(NAME entity_registry COMMAND test_entity_registry)

add_executable(test_entity_registry_alloc test/test_entity_registry_alloc.cpp engine/world/entity_registry.cpp)
add_test(NAME entity_registry_alloc COMMAND test_entity_registry_alloc)

add_executable(test_world_state test/test_world_state.cpp
    engine/core/simulation_clock.cpp engine/core/simulation_loop.cpp
    engine/world/entity_registry.cpp engine/world/event_history.cpp)
add_test(NAME world_state COMMAND test_world_state)

add_executable(test_event_history test/test_event_history.cpp engine/world/event_history.cpp)
add_test(NAME event_history COMMAND test_event_history)

add_executable(test_world_snapshot test/test_world_snapshot.cpp
    engine/core/simulation_clock.cpp engine/core/simulation_loop.cpp
    engine/world/entity_registry.cpp engine/world/event_history.cpp
    engine/world/world_snapshot.cpp)
add_test(NAME world_snapshot COMMAND test_world_snapshot)

add_executable(test_snapshot_alloc test/test_snapshot_alloc.cpp
    engine/core/simulation_clock.cpp engine/core/simulation_loop.cpp
    engine/world/entity_registry.cpp engine/world/event_history.cpp
    engine/world/world_snapshot.cpp)
add_test(NAME snapshot_alloc COMMAND test_snapshot_alloc)
