include(GNUInstallDirs)

# General-purpose facilities. Depends on nothing else in this tree.
add_library(universe_simulation_core STATIC
    utils/parse_integer.cpp)
add_library(universe_simulation::core ALIAS universe_simulation_core)
set_target_properties(universe_simulation_core PROPERTIES EXPORT_NAME core)

configure_file(version.hpp.in ${PROJECT_BINARY_DIR}/generated/core/version.hpp @ONLY)

target_include_directories(universe_simulation_core PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}>)
target_compile_features(universe_simulation_core PUBLIC cxx_std_23)
target_link_libraries(universe_simulation_core PUBLIC fmt::fmt)

set_warnings(universe_simulation_core)
enable_hardening(universe_simulation_core)
enable_coverage(universe_simulation_core)
