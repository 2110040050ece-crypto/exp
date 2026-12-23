cmake_minimum_required(VERSION 3.20)
project(ProjectGenesis LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(genesis
    main.cpp
    engine/core/simulation_clock.cpp
    engine/core/simulation_loop.cpp
)

enable_testing()
add_executable(test_simulation_loop
    test/test_simulation_loop.cpp
    engine/core/simulation_clock.cpp
    engine/core/simulation_loop.cpp
)
add_test(NAME simulation_loop COMMAND test_simulation_loop)