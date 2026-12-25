# The benchmark tree mirrors src/:  <module>/<group>/<component>.bench.cpp
#
# Measure a Release build. For the end-to-end speed of a program, prefer an
# external load generator; these are for isolated components.
add_executable(my_project_benchmark
    core/utils/parse_integer.bench.cpp)
target_link_libraries(my_project_benchmark PRIVATE
    benchmark::benchmark_main
    my_project::core)
set_warnings(my_project_benchmark)
copy_sanitizer_runtime(my_project_benchmark)
