# Draws a scene with Metal, through metal-cpp. macOS only.
add_library(universe_simulation_render STATIC
    frame_uniforms.cpp
    metal_cpp.cpp
    renderer.cpp)
add_library(universe_simulation::render ALIAS universe_simulation_render)
target_include_directories(universe_simulation_render SYSTEM PRIVATE ${METAL_CPP_INCLUDE_DIR})
target_link_libraries(universe_simulation_render
    PUBLIC universe_simulation::core
           universe_simulation::scene
    PRIVATE fmt::fmt
            spdlog::spdlog
            "-framework Foundation"
            "-framework Metal")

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

# Compile the Metal file `source` into the library `output`, and again when it or
# one of the headers given after it changes. The tests use it too, so that they
# run the shader code as the application has it.
function(compile_metal_library output source)
    add_custom_command(
        OUTPUT ${output}
        COMMAND ${XCRUN} -sdk macosx metal -std=metal3.0 -Wall -Wextra -Wno-c++17-extensions
                -frecord-sources
                -I ${PROJECT_SOURCE_DIR}/src -o ${output} ${source}
        DEPENDS ${source} ${ARGN}
        COMMENT "Compiling ${source}"
        VERBATIM)
endfunction()

# -frecord-sources lets Xcode's GPU debugger show the shader's source.
# Metal 3 is based on C++14, but its compiler accepts the C++17 in shader_types.h,
# which is also C++.
set(_shader ${CMAKE_CURRENT_SOURCE_DIR}/shaders/black_hole.metal)
set(_library ${CMAKE_CURRENT_BINARY_DIR}/black_hole.metallib)
compile_metal_library(${_library} ${_shader}
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/color.h
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/disk.h
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/light_path.h
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/noise.h
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/ray_record.h
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/sky.h
    ${CMAKE_CURRENT_SOURCE_DIR}/shader_types.h)
add_custom_target(universe_simulation_shaders DEPENDS ${_library})
# The application packs it into its bundle.
set_target_properties(universe_simulation_shaders PROPERTIES METAL_LIBRARY ${_library})
