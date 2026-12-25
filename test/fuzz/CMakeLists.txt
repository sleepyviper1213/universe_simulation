# One harness per entry point: <name>.fuzz.cpp with an LLVMFuzzerTestOneInput().
#
# With MY_PROJECT_BUILD_FUZZERS it links libFuzzer (cmake/Fuzzing.cmake);
# otherwise it links replay_main.cpp. Either way CTest replays corpus/<name>/,
# so every input checked in there runs in every preset.

# Every harness; the fuzz build preset builds this target.
add_custom_target(my_project_fuzzers)

function(my_project_add_fuzzer name)
    cmake_parse_arguments(PARSE_ARGV 1 FUZZ "" "" "LIBS")
    set(target my_project_fuzz_${name})
    add_executable(${target} ${name}.fuzz.cpp)
    target_link_libraries(${target} PRIVATE ${FUZZ_LIBS} fmt::fmt)
    set_warnings(${target})
    copy_sanitizer_runtime(${target})
    add_dependencies(my_project_fuzzers ${target})

    if(MY_PROJECT_BUILD_FUZZERS)
        target_link_options(${target} PRIVATE -fsanitize=fuzzer)
        set(replay_args -runs=0)
    else()
        target_sources(${target} PRIVATE replay_main.cpp)
        set(replay_args)
    endif()

    add_test(NAME fuzz.${name}.corpus
             COMMAND ${target} ${replay_args} "${CMAKE_CURRENT_SOURCE_DIR}/corpus/${name}")
endfunction()

my_project_add_fuzzer(parse_integer LIBS my_project::core)
