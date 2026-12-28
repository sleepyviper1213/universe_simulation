# Draws a scene with Metal, through metal-cpp. macOS only.
add_library(universe_simulation_render STATIC
    frame_uniforms.cpp
    metal_cpp.cpp
    renderer.cpp
    upscaler.mm)
add_library(universe_simulation::render ALIAS universe_simulation_render)
target_include_directories(universe_simulation_render SYSTEM PRIVATE ${METAL_CPP_INCLUDE_DIR})
target_link_libraries(universe_simulation_render
    PUBLIC universe_simulation::core
           universe_simulation::scene
    PRIVATE fmt::fmt
            spdlog::spdlog
            "-framework Foundation"
            "-framework Metal")

# Without MetalFX, which came with the SDK of macOS 13, upscaler.mm does nothing.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
try_compile(UNIVERSE_SIMULATION_HAS_METALFX
    SOURCE_FROM_CONTENT metalfx.mm "#import <MetalFX/MetalFX.h>\n")
unset(CMAKE_TRY_COMPILE_TARGET_TYPE)
if(UNIVERSE_SIMULATION_HAS_METALFX)
    target_link_libraries(universe_simulation_render PRIVATE "-framework MetalFX")
endif()

set_warnings(universe_simulation_render)
enable_hardening(universe_simulation_render)
enable_coverage(universe_simulation_render)

# The shaders are compiled here, so that a mistake in one fails the build and not
# the program. Running the compiler is the only sure test: since Xcode 26 the
# `metal` command exists even when the toolchain behind it was never downloaded.
find_program(XCRUN xcrun REQUIRED)
execute_process(
    COMMAND ${XCRUN} -sdk macosx metal --version
    RESULT_VARIABLE _metal_status
    OUTPUT_QUIET ERROR_VARIABLE _metal_error)
if(NOT _metal_status EQUAL 0)
    message(FATAL_ERROR
        "The Metal compiler does not run:\n${_metal_error}\n"
        "It comes with Xcode, not with the Command Line Tools. Install Xcode, then:\n"
        "  sudo xcode-select -s /Applications/Xcode.app\n"
        "  sudo xcodebuild -license accept\n"
        "  sudo xcodebuild -runFirstLaunch\n"
        "  xcodebuild -downloadComponent MetalToolchain   # Xcode 26 and newer")
endif()

set(_shader ${CMAKE_CURRENT_SOURCE_DIR}/shaders/black_hole.metal)
set(_library ${CMAKE_CURRENT_BINARY_DIR}/black_hole.metallib)
# -frecord-sources lets Xcode's GPU debugger show the shader's source.
# Metal 3 is based on C++14, but its compiler accepts the C++17 in shader_types.h,
# which is also C++.
add_custom_command(
    OUTPUT ${_library}
    COMMAND ${XCRUN} -sdk macosx metal -std=metal3.0 -Wall -Wextra -Wno-c++17-extensions
            -frecord-sources
            -I ${PROJECT_SOURCE_DIR}/src -o ${_library} ${_shader}
    DEPENDS ${_shader} ${CMAKE_CURRENT_SOURCE_DIR}/shader_types.h
    COMMENT "Compiling black_hole.metal"
    VERBATIM)
add_custom_target(universe_simulation_shaders DEPENDS ${_library})
# The application packs it into its bundle.
set_target_properties(universe_simulation_shaders PROPERTIES METAL_LIBRARY ${_library})
