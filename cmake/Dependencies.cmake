include_guard(GLOBAL)

# Every package here comes from vcpkg.json, except Qt. A package a library exposes in its
# public headers must also be found in cmake/Config.cmake.in.
find_package(fmt CONFIG REQUIRED)
find_package(Eigen3 CONFIG REQUIRED)
find_package(mp-units CONFIG REQUIRED)

if(UNIVERSE_SIMULATION_BUILD_APP)
    find_package(spdlog CONFIG REQUIRED)
    find_path(METAL_CPP_INCLUDE_DIR Metal/Metal.hpp PATH_SUFFIXES metal-cpp REQUIRED)
    # Installed separately (brew install qtdeclarative, or Qt's own installer with
    # CMAKE_PREFIX_PATH): building it through vcpkg takes the better part of an hour.
    find_package(Qt6 6.5 CONFIG REQUIRED COMPONENTS Quick)
endif()

if(UNIVERSE_SIMULATION_BUILD_TESTS)
    find_package(Catch2 3 CONFIG REQUIRED)
    if(UNIVERSE_SIMULATION_BUILD_UI_TESTS)
        # From where the application's Qt comes from; see above.
        find_package(Qt6 6.5 CONFIG REQUIRED COMPONENTS Quick QuickTest)
    endif()
endif()

if(UNIVERSE_SIMULATION_BUILD_BENCHMARKS)
    find_package(benchmark CONFIG REQUIRED)
endif()
