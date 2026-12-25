include_guard(GLOBAL)

# Installs the core and physics libraries with their headers, and the application, so that another
# project can use:  find_package(universe_simulation CONFIG) + universe_simulation::core

include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

set(_prj_cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}")

install(
    TARGETS universe_simulation_core universe_simulation_physics
    EXPORT universe_simulationTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The bundle still loads Qt from where it was found; run macdeployqt on it
# before giving it to someone else.
if(UNIVERSE_SIMULATION_BUILD_APP)
    install(TARGETS universe_simulation_app BUNDLE DESTINATION .)
endif()

# Headers live next to their sources. They go under include/universe_simulation/, which
# the target puts on the include path, so "core/..." stays the spelling.
install(
    DIRECTORY ${PROJECT_SOURCE_DIR}/src/core ${PROJECT_SOURCE_DIR}/src/physics
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
    FILES_MATCHING
    PATTERN "*.hpp")
install(FILES ${PROJECT_BINARY_DIR}/generated/core/version.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}/core)

install(
    EXPORT universe_simulationTargets
    NAMESPACE universe_simulation::
    DESTINATION ${_prj_cmake_dir})

write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/universe_simulationConfigVersion.cmake"
    COMPATIBILITY SameMajorVersion)
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/Config.cmake.in"
    "${PROJECT_BINARY_DIR}/universe_simulationConfig.cmake"
    INSTALL_DESTINATION ${_prj_cmake_dir})
install(FILES "${PROJECT_BINARY_DIR}/universe_simulationConfig.cmake"
              "${PROJECT_BINARY_DIR}/universe_simulationConfigVersion.cmake"
        DESTINATION ${_prj_cmake_dir})
unset(_prj_cmake_dir)

# cpack --config build/<preset>/CPackConfig.cmake -C Release
if(PROJECT_IS_TOP_LEVEL)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_FILE_NAME
        "${PROJECT_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
    include(CPack)
endif()
