include(GNUInstallDirs)

# Physics in double precision. No graphics, no window.
add_library(universe_simulation_physics STATIC
    black_hole.cpp
    orbit.cpp
    photon.cpp
    roche.cpp
    rotating_black_hole.cpp
    rotating_orbit.cpp
    rotating_photon.cpp)
add_library(universe_simulation::physics ALIAS universe_simulation_physics)
set_target_properties(universe_simulation_physics PROPERTIES EXPORT_NAME physics)

target_include_directories(universe_simulation_physics PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}>)
target_link_libraries(universe_simulation_physics PUBLIC
    universe_simulation::core
    Eigen3::Eigen
    mp-units::mp-units)

set_warnings(universe_simulation_physics)
enable_hardening(universe_simulation_physics)
enable_coverage(universe_simulation_physics)
