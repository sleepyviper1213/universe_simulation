include(GNUInstallDirs)

# General-purpose facilities, headers only. Depends on nothing else in this tree.
add_library(universe_simulation_core INTERFACE)
add_library(universe_simulation::core ALIAS universe_simulation_core)
set_target_properties(universe_simulation_core PROPERTIES EXPORT_NAME core)

configure_file(version.hpp.in ${PROJECT_BINARY_DIR}/generated/core/version.hpp @ONLY)

target_include_directories(universe_simulation_core INTERFACE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}>)
target_link_libraries(universe_simulation_core INTERFACE fmt::fmt)
