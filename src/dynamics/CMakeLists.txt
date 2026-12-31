# Bodies that move, on a thread of their own. Knows nothing about light or drawing.
find_package(Threads REQUIRED)

add_library(universe_simulation_dynamics STATIC
    probe_set.cpp
    probe_thread.cpp)
add_library(universe_simulation::dynamics ALIAS universe_simulation_dynamics)
target_link_libraries(universe_simulation_dynamics
    PUBLIC universe_simulation::physics
           Threads::Threads)

set_warnings(universe_simulation_dynamics)
enable_hardening(universe_simulation_dynamics)
enable_coverage(universe_simulation_dynamics)
