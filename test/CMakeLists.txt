# The unit test tree mirrors src/:  unit/<module>/<group>/<component>.test.cpp
include(Catch)

add_executable(my_project_unit_test
    unit/core/config.test.cpp
    unit/core/error/must.test.cpp
    unit/core/error/verify.test.cpp
    unit/core/utils/parse_integer.test.cpp)
target_link_libraries(my_project_unit_test PRIVATE
    Catch2::Catch2WithMain
    my_project::core)
set_warnings(my_project_unit_test)
enable_coverage(my_project_unit_test)
copy_sanitizer_runtime(my_project_unit_test)

# Each Catch2 tag is also a CTest label: tag a test that waits on the real clock
# [timing], and the sanitizer test presets leave it out. Discovery runs at test
# time, so a program that cannot start fails the tests, not the build.
catch_discover_tests(my_project_unit_test ADD_TAGS_AS_LABELS DISCOVERY_MODE PRE_TEST)

# A failed VERIFY, MUST or EXPECT ends the process, so they get a program of
# their own.
add_executable(my_project_verify_abort unit/core/error/verify_abort.cpp)
target_link_libraries(my_project_verify_abort PRIVATE my_project::core)
set_warnings(my_project_verify_abort)
copy_sanitizer_runtime(my_project_verify_abort)
foreach(check IN ITEMS verify must expect)
    add_test(NAME ${check}.abort COMMAND my_project_verify_abort ${check})
endforeach()
set_tests_properties(verify.abort PROPERTIES
    PASS_REGULAR_EXPRESSION "VERIFY failed: argc < 0.*verify_abort.cpp:.*the reason")
set_tests_properties(must.abort PROPERTIES
    PASS_REGULAR_EXPRESSION "failed: my_project::parse_integer.*verify_abort.cpp:.*error: 'x' is not an integer")
set_tests_properties(expect.abort PROPERTIES
    PASS_REGULAR_EXPRESSION "failed: my_project::parse_integer.*verify_abort.cpp:.*the reason.*error: 'x' is not an integer")
set_tests_properties(verify.abort must.abort expect.abort PROPERTIES
    FAIL_REGULAR_EXPRESSION "continued after"
    TIMEOUT 30)

add_subdirectory(fuzz)
