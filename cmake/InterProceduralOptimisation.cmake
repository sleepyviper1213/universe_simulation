include_guard(GLOBAL)

if(NOT UNIVERSE_SIMULATION_ENABLE_IPO)
    message(STATUS "IPO/LTO: off (UNIVERSE_SIMULATION_ENABLE_IPO=OFF)")
    return()
endif()

set(_prj_link_default "${CMAKE_LINKER_TYPE}")
set(_prj_link_lto "${CMAKE_LINKER_TYPE}")
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_LINKER_TYPE STREQUAL "LLD")
    set(_prj_link_lto BFD)
endif()

set(CMAKE_LINKER_TYPE "${_prj_link_lto}")
include(CheckIPOSupported)
check_ipo_supported(RESULT _prj_has_ipo OUTPUT _prj_ipo_log LANGUAGES CXX)
set(CMAKE_LINKER_TYPE "${_prj_link_default}")

if(NOT _prj_has_ipo)
    message(WARNING
            "IPO/LTO: ${CMAKE_CXX_COMPILER_ID} cannot link with it here — "
            "building without. ${_prj_ipo_log}")
    return()
endif()

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
# Not RelWithDebInfo: it is the instrumented development build (ASan+UBSan), and
# ThinLTO with it failed to link a libFuzzer replay harness on Clang (an
# undefined std::string::swap that the sanitizer-only configurations never hit).

if(_prj_link_lto STREQUAL _prj_link_default)
    message(STATUS "IPO/LTO: on for Release")
else()
    set(CMAKE_LINKER_TYPE
        "$<IF:$<CONFIG:Release>,${_prj_link_lto},${_prj_link_default}>")
    message(STATUS
            "IPO/LTO: on for Release, which links with "
            "${_prj_link_lto} — ${_prj_link_default} cannot read this compiler's "
            "LTO objects. Other configurations keep ${_prj_link_default}.")
endif()

unset(_prj_link_default)
unset(_prj_link_lto)
unset(_prj_has_ipo)
unset(_prj_ipo_log)
