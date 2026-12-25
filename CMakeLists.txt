cmake_minimum_required(VERSION 3.30)

project(
    my_project
    VERSION 0.1.0
    DESCRIPTION "A C++23 project"
    LANGUAGES CXX)

include(cmake/ProjectOptions.cmake)
include(cmake/Dependencies.cmake)

add_subdirectory(src)

if(MY_PROJECT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

if(MY_PROJECT_BUILD_BENCHMARKS)
    add_subdirectory(benchmark)
endif()

if(MY_PROJECT_INSTALL)
    include(cmake/Install.cmake)
endif()
