include_guard(GLOBAL)
include(CheckCXXCompilerFlag)

set(UNIVERSE_SIMULATION_COVERAGE_CONFIGS Debug RelWithDebInfo)

if(UNIVERSE_SIMULATION_ENABLE_COVERAGE)
    if(MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR
            "UNIVERSE_SIMULATION_ENABLE_COVERAGE is ON but ${CMAKE_CXX_COMPILER_ID} has "
            "no coverage backend here. Use GCC or Clang (the -coverage presets).")
    endif()

    if(CMAKE_CONFIGURATION_TYPES)
        set(UNIVERSE_SIMULATION_COVERAGE_TREE_CONFIGS "${CMAKE_CONFIGURATION_TYPES}")
    else()
        set(UNIVERSE_SIMULATION_COVERAGE_TREE_CONFIGS "${CMAKE_BUILD_TYPE}")
    endif()

    set(UNIVERSE_SIMULATION_COVERAGE_USABLE_CONFIGS "")
    foreach(_config IN LISTS UNIVERSE_SIMULATION_COVERAGE_TREE_CONFIGS)
        if("${_config}" IN_LIST UNIVERSE_SIMULATION_COVERAGE_CONFIGS)
            list(APPEND UNIVERSE_SIMULATION_COVERAGE_USABLE_CONFIGS "${_config}")
        endif()
    endforeach()

    if(NOT UNIVERSE_SIMULATION_COVERAGE_TREE_CONFIGS)
        set(UNIVERSE_SIMULATION_COVERAGE_TREE_CONFIGS
            "no configuration (CMAKE_BUILD_TYPE is empty)")
    endif()

    if(NOT UNIVERSE_SIMULATION_COVERAGE_USABLE_CONFIGS)
        message(FATAL_ERROR
            "UNIVERSE_SIMULATION_ENABLE_COVERAGE is ON but this tree builds "
            "${UNIVERSE_SIMULATION_COVERAGE_TREE_CONFIGS}. Instrumentation is gated to "
            "${UNIVERSE_SIMULATION_COVERAGE_CONFIGS}, so every line would report as "
            "unexecuted. Configure one of those, or use a -coverage preset.")
    endif()

    check_cxx_compiler_flag(-fprofile-update=atomic
        UNIVERSE_SIMULATION_HAS_PROFILE_UPDATE_ATOMIC)

    cmake_language(DEFER CALL _universe_simulation_write_coverage_manifest)
endif()

# llvm-cov needs every instrumented artefact named; each target carries
# its own coverage mapping. Recording the targets and
# resolving them with file(GENERATE) hands a coverage script the build
# system's own answer, per configuration, instead of a guess reconstructed by
# matching module names against everything on disk.
function(_universe_simulation_write_coverage_manifest)
    get_property(_targets GLOBAL PROPERTY UNIVERSE_SIMULATION_COVERAGE_TARGETS)
    if(NOT _targets)
        return()
    endif()

    set(_content "")
    foreach(_target IN LISTS _targets)
        string(APPEND _content "$<TARGET_FILE:${_target}>\n")
    endforeach()

    list(JOIN UNIVERSE_SIMULATION_COVERAGE_CONFIGS "," _configs)
    file(GENERATE
        OUTPUT "${CMAKE_BINARY_DIR}/coverage-objects-$<CONFIG>.txt"
        CONTENT "${_content}"
        CONDITION "$<CONFIG:${_configs}>")
endfunction()

function(enable_coverage target)
    if(NOT UNIVERSE_SIMULATION_ENABLE_COVERAGE)
        return()
    endif()

    set_property(GLOBAL APPEND PROPERTY UNIVERSE_SIMULATION_COVERAGE_TARGETS "${target}")

    list(JOIN UNIVERSE_SIMULATION_COVERAGE_CONFIGS "," _configs)
    set(_when "$<CONFIG:${_configs}>")

    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
        target_compile_options(${target} PRIVATE "$<${_when}:--coverage>")
        # GCC-only, and a driver error under clang-tidy. Absolute paths in the
        # .gcno are a convenience; gcovr is given --root either way.
        if(NOT CMAKE_CXX_CLANG_TIDY)
            target_compile_options(${target} PRIVATE
                "$<${_when}:-fprofile-abs-path>")
        endif()
        # PUBLIC: whatever links an instrumented library needs the runtime too.
        target_link_options(${target} PUBLIC "$<${_when}:--coverage>")
    else()
        target_compile_options(${target} PRIVATE
            "$<${_when}:-fprofile-instr-generate>"
            "$<${_when}:-fcoverage-mapping>")
        target_link_options(${target} PUBLIC
            "$<${_when}:-fprofile-instr-generate>")
    endif()

    # In a multithreaded program a non-atomic counter
    # update is a data race that silently undercounts.
    if(UNIVERSE_SIMULATION_HAS_PROFILE_UPDATE_ATOMIC)
        target_compile_options(${target} PRIVATE
            "$<${_when}:-fprofile-update=atomic>")
    endif()
endfunction()
