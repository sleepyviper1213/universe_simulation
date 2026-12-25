cmake_minimum_required(VERSION 3.30)

project(
    universe_simulation
    VERSION 0.1.0
    DESCRIPTION "Universe simulation"
    LANGUAGES CXX)

include(cmake/ProjectOptions.cmake)
include(cmake/Dependencies.cmake)

add_subdirectory(src)

if(UNIVERSE_SIMULATION_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

if(UNIVERSE_SIMULATION_BUILD_BENCHMARKS)
    add_subdirectory(benchmark)
endif()

if(UNIVERSE_SIMULATION_INSTALL)
    include(cmake/Install.cmake)
endif()
