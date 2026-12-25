add_executable(universe_simulation_app main.cpp)
set_target_properties(universe_simulation_app PROPERTIES OUTPUT_NAME universe_simulation EXPORT_NAME app)
target_link_libraries(universe_simulation_app PRIVATE
    universe_simulation::core
    CLI11::CLI11
    spdlog::spdlog)

set_warnings(universe_simulation_app)
enable_hardening(universe_simulation_app)
enable_coverage(universe_simulation_app)
copy_sanitizer_runtime(universe_simulation_app)
