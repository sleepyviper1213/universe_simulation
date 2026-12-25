include(GNUInstallDirs)

# General-purpose facilities. Depends on nothing else in this tree.
add_library(my_project_core STATIC
    utils/parse_integer.cpp)
add_library(my_project::core ALIAS my_project_core)
set_target_properties(my_project_core PROPERTIES EXPORT_NAME core)

configure_file(version.hpp.in ${PROJECT_BINARY_DIR}/generated/core/version.hpp @ONLY)

target_include_directories(my_project_core PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}>)
target_compile_features(my_project_core PUBLIC cxx_std_23)
target_link_libraries(my_project_core PUBLIC fmt::fmt)

set_warnings(my_project_core)
enable_hardening(my_project_core)
enable_coverage(my_project_core)
