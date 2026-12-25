include_guard(GLOBAL)

# AUTO: ASan + UBSan in the Debug and RelWithDebInfo configurations of this
# tree (top-level GCC/Clang builds, not Windows), when a link probe shows them
# working. No new configuration type: the flags go to the two configurations
# people develop in. Release is never instrumented. UNIVERSE_SIMULATION_SANITIZER=OFF turns it
# off; AUTO can sit in a list with other families (AUTO;Thread).

if(NOT PROJECT_IS_TOP_LEVEL)
    return()
endif()

if(WIN32 OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(STATUS "sanitizers: AUTO needs GCC or Clang outside Windows; Debug and RelWithDebInfo stay uninstrumented")
    return()
endif()

include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS "-fsanitize=address,undefined")
set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=address,undefined")
check_cxx_source_compiles("int main() { return 0; }" UNIVERSE_SIMULATION_HAS_ASAN_UBSAN)
unset(CMAKE_REQUIRED_FLAGS)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(NOT UNIVERSE_SIMULATION_HAS_ASAN_UBSAN)
    message(STATUS "sanitizers: ASan+UBSan probe failed; Debug and RelWithDebInfo stay uninstrumented")
    return()
endif()

set(UNIVERSE_SIMULATION_SANITIZE_AUTO_ACTIVE TRUE)
set(_prj_dbg "$<CONFIG:Debug,RelWithDebInfo>")
foreach(_f -fsanitize=address,undefined ${UNIVERSE_SIMULATION_UBSAN_EXTRA_FLAGS}
           -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_compile_options("$<${_prj_dbg}:${_f}>")
    add_link_options("$<${_prj_dbg}:${_f}>")
endforeach()
# Abseil poisons and versions its tables under ASan; dependencies built without
# it must not (see Address.cmake).
if(NOT VCPKG_TARGET_TRIPLET MATCHES "-asan$")
    add_compile_definitions("$<${_prj_dbg}:NDEBUG_SANITIZER>")
endif()
unset(_prj_dbg)
message(STATUS "sanitizers: Debug and RelWithDebInfo build with ASan+UBSan")
