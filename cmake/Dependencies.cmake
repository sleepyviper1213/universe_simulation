include_guard(GLOBAL)

# Every package here comes from vcpkg.json. A package a library exposes in its
# public headers must also be found in cmake/Config.cmake.in.
find_package(fmt CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)

if(UNIVERSE_SIMULATION_BUILD_TESTS)
    find_package(Catch2 3 CONFIG REQUIRED)
endif()

if(UNIVERSE_SIMULATION_BUILD_BENCHMARKS)
    find_package(benchmark CONFIG REQUIRED)
endif()
