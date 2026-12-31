# Runs shader code on the GPU, in kernels of its own, and compares it with the
# physics on the CPU. A program apart: it needs Metal. The other tests of render
# are in it too, as that is only built where Metal is.
set(_shaders ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(_library ${CMAKE_CURRENT_BINARY_DIR}/light_path_test.metallib)
compile_metal_library(${_library} ${_shaders}/light_path.test.metal
    ${_shaders}/test_ray.h
    ${PROJECT_SOURCE_DIR}/src/render/shaders/light_path.h
    ${PROJECT_SOURCE_DIR}/src/render/shader_types.h)
add_custom_target(universe_simulation_test_shaders DEPENDS ${_library})

add_executable(universe_simulation_shader_test
    frame_uniforms.test.cpp
    shaders/light_path.test.cpp)
add_dependencies(universe_simulation_shader_test universe_simulation_test_shaders)
target_compile_definitions(universe_simulation_shader_test PRIVATE
    TEST_SHADER_LIBRARY="${_library}")
target_include_directories(universe_simulation_shader_test SYSTEM PRIVATE ${METAL_CPP_INCLUDE_DIR})
# render holds the definitions of metal-cpp's symbols. A program without a window
# finds no GPU unless it links CoreGraphics.
target_link_libraries(universe_simulation_shader_test PRIVATE
    Catch2::Catch2WithMain
    universe_simulation::render
    "-framework CoreGraphics")
set_warnings(universe_simulation_shader_test)
enable_coverage(universe_simulation_shader_test)
copy_sanitizer_runtime(universe_simulation_shader_test)

catch_discover_tests(universe_simulation_shader_test ADD_TAGS_AS_LABELS DISCOVERY_MODE PRE_TEST)
