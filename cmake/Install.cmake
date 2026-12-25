include_guard(GLOBAL)

# Installs the core library, its headers and the application, so that another
# project can use:  find_package(my_project CONFIG) + my_project::core

include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

set(_prj_cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}")

install(
    TARGETS my_project_core my_project_app
    EXPORT my_projectTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Headers live next to their sources. They go under include/my_project/, which
# the target puts on the include path, so "core/..." stays the spelling.
install(
    DIRECTORY ${PROJECT_SOURCE_DIR}/src/core
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}
    FILES_MATCHING
    PATTERN "*.hpp")
install(FILES ${PROJECT_BINARY_DIR}/generated/core/version.hpp
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}/core)

install(
    EXPORT my_projectTargets
    NAMESPACE my_project::
    DESTINATION ${_prj_cmake_dir})

write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/my_projectConfigVersion.cmake"
    COMPATIBILITY SameMajorVersion)
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/Config.cmake.in"
    "${PROJECT_BINARY_DIR}/my_projectConfig.cmake"
    INSTALL_DESTINATION ${_prj_cmake_dir})
install(FILES "${PROJECT_BINARY_DIR}/my_projectConfig.cmake"
              "${PROJECT_BINARY_DIR}/my_projectConfigVersion.cmake"
        DESTINATION ${_prj_cmake_dir})
unset(_prj_cmake_dir)

# cpack --config build/<preset>/CPackConfig.cmake -C Release
if(PROJECT_IS_TOP_LEVEL)
    set(CPACK_GENERATOR ZIP)
    set(CPACK_PACKAGE_FILE_NAME
        "${PROJECT_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
    include(CPack)
endif()
