# What is on screen: the camera, the settings and the clock.
add_library(universe_simulation_scene STATIC
    auto_scale.cpp
    orbit_camera.cpp
    scene.cpp
    sight.cpp)
add_library(universe_simulation::scene ALIAS universe_simulation_scene)
target_link_libraries(universe_simulation_scene PUBLIC universe_simulation::physics)

set_warnings(universe_simulation_scene)
enable_hardening(universe_simulation_scene)
enable_coverage(universe_simulation_scene)
