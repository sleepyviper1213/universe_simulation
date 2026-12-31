# The unit test tree mirrors src/:  unit/<module>/<group>/<component>.test.cpp
include(Catch)

add_executable(universe_simulation_unit_test
    unit/core/error/must.test.cpp
    unit/core/error/verify.test.cpp
    unit/dynamics/probe_set.test.cpp
    unit/dynamics/probe_thread.test.cpp
    unit/physics/black_hole.test.cpp
    unit/physics/orbit.test.cpp
    unit/physics/photon.test.cpp
    unit/physics/roche.test.cpp
    unit/physics/rotating_black_hole.test.cpp
    unit/physics/rotating_orbit.test.cpp
    unit/physics/rotating_photon.test.cpp
    unit/physics/runge_kutta.test.cpp
    unit/scene/auto_scale.test.cpp
    unit/scene/orbit_camera.test.cpp
    unit/scene/scene.test.cpp
    unit/scene/sight.test.cpp)
target_link_libraries(universe_simulation_unit_test PRIVATE
    Catch2::Catch2WithMain
    universe_simulation::core
    universe_simulation::dynamics
    universe_simulation::scene)
set_warnings(universe_simulation_unit_test)
enable_coverage(universe_simulation_unit_test)
copy_sanitizer_runtime(universe_simulation_unit_test)

# Each Catch2 tag is also a CTest label: tag a test that waits on the real clock
# [timing], and the sanitizer test presets leave it out. Discovery runs at test
# time, so a program that cannot start fails the tests, not the build.
catch_discover_tests(universe_simulation_unit_test ADD_TAGS_AS_LABELS DISCOVERY_MODE PRE_TEST)

# A failed VERIFY, MUST or EXPECT ends the process, so they get a program of
# their own.
add_executable(universe_simulation_verify_abort unit/core/error/verify_abort.cpp)
target_link_libraries(universe_simulation_verify_abort PRIVATE universe_simulation::core)
set_warnings(universe_simulation_verify_abort)
copy_sanitizer_runtime(universe_simulation_verify_abort)
foreach(check IN ITEMS verify must expect)
    add_test(NAME ${check}.abort COMMAND universe_simulation_verify_abort ${check})
endforeach()
set_tests_properties(verify.abort PROPERTIES
    PASS_REGULAR_EXPRESSION "VERIFY failed: argc < 0.*verify_abort.cpp:.*the reason")
set_tests_properties(must.abort PROPERTIES
    PASS_REGULAR_EXPRESSION "failed: failed.*verify_abort.cpp:.*error: 42")
set_tests_properties(expect.abort PROPERTIES
    PASS_REGULAR_EXPRESSION "failed: failed.*verify_abort.cpp:.*the reason.*error: 42")
set_tests_properties(verify.abort must.abort expect.abort PROPERTIES
    FAIL_REGULAR_EXPRESSION "continued after"
    TIMEOUT 30)

# The shaders run only where Metal is.
if(UNIVERSE_SIMULATION_BUILD_APP)
    add_subdirectory(unit/render)
endif()

if(UNIVERSE_SIMULATION_BUILD_UI_TESTS)
    add_subdirectory(unit/app)
endif()

add_subdirectory(fuzz)
