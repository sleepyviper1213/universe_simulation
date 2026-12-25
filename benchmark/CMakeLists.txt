# The benchmark tree mirrors src/:  <module>/<group>/<component>.bench.cpp
#
# Measure a Release build. For the end-to-end speed of a program, prefer an
# external load generator; these are for isolated components.
add_executable(universe_simulation_benchmark
    core/utils/parse_integer.bench.cpp)
target_link_libraries(universe_simulation_benchmark PRIVATE
    benchmark::benchmark_main
    universe_simulation::core)
set_warnings(universe_simulation_benchmark)
copy_sanitizer_runtime(universe_simulation_benchmark)
