include_guard(GLOBAL)


set(UNIVERSE_SIMULATION_SANITIZER_CONFIGS "")

function(copy_sanitizer_runtime target)
    # Stub. sanitizers/Address.cmake replaces this with the MSVC DLL staging
    # command when AddressSanitizer is registered.
endfunction()

function(_universe_simulation_add_sanitizer_flags config)
    set(_cond "$<CONFIG:${config}>")
    set(_opts)
    foreach(_f IN LISTS ARGN)
        list(APPEND _opts "$<${_cond}:${_f}>")
    endforeach()
    add_compile_options(${_opts})
    add_link_options(${_opts})
endfunction()

# Extra flags for configurations that enable UBSan.
#
# -fsanitize=function makes every C++ `throw` abort ("terminating due to
# uncaught exception") with Homebrew LLVM on macOS, even when a handler exists:
# a ten-line throw/catch program fails with it and passes without it, on every
# other UBSan check and with ASan alone. Switch only that check off there; the
# rest of UBSan stays on. Other platforms keep the full set.
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(UNIVERSE_SIMULATION_UBSAN_EXTRA_FLAGS -fno-sanitize=function)
else()
    set(UNIVERSE_SIMULATION_UBSAN_EXTRA_FLAGS)
endif()

function(_universe_simulation_sanitizer_uninstrumented config reason)
    message(STATUS "${reason}; '${config}' builds WITHOUT instrumentation.")
endfunction()

# Set by sanitizers/Auto.cmake; Hardening.cmake reads it.
set(UNIVERSE_SIMULATION_SANITIZE_AUTO_ACTIVE FALSE)

if(NOT UNIVERSE_SIMULATION_SANITIZER)
    set(UNIVERSE_SIMULATION_SANITIZER_CONFIGS
        ""
        CACHE INTERNAL "Registered sanitizer configuration type names" FORCE)
    message(
        STATUS
            "sanitizers: configs not registered (UNIVERSE_SIMULATION_SANITIZER=OFF)")
    return()
endif()
# ---------------------------------------------------------------------------
# Register <Name> as a RelWithDebInfo-based configuration type
# ---------------------------------------------------------------------------
macro(_universe_simulation_register_sanitizer_config config_name)
    string(TOUPPER "${config_name}" _prj_san_upper)

    if(CMAKE_CONFIGURATION_TYPES
       AND NOT UNIVERSE_SIMULATION_ENABLE_COVERAGE
       AND NOT "${config_name}" IN_LIST CMAKE_CONFIGURATION_TYPES)
        list(APPEND CMAKE_CONFIGURATION_TYPES "${config_name}")
        set(CMAKE_CONFIGURATION_TYPES
            "${CMAKE_CONFIGURATION_TYPES}"
            CACHE STRING "Supported configuration types" FORCE)
    endif()

    foreach(_lang C CXX)
        set(CMAKE_${_lang}_FLAGS_${_prj_san_upper}
            "${CMAKE_${_lang}_FLAGS_RELWITHDEBINFO}"
            CACHE
                STRING
                "Flags used by the ${_lang} compiler for the ${config_name} build type."
                FORCE)
        mark_as_advanced(CMAKE_${_lang}_FLAGS_${_prj_san_upper})
    endforeach()

    foreach(_type EXE SHARED MODULE STATIC)
        set(CMAKE_${_type}_LINKER_FLAGS_${_prj_san_upper}
            "${CMAKE_${_type}_LINKER_FLAGS_RELWITHDEBINFO}"
            CACHE
                STRING
                "Linker flags for ${_type} targets in the ${config_name} build type."
                FORCE)
        mark_as_advanced(CMAKE_${_type}_LINKER_FLAGS_${_prj_san_upper})
    endforeach()

    set(CMAKE_MAP_IMPORTED_CONFIG_${_prj_san_upper} Release RelWithDebInfo "")
    list(APPEND UNIVERSE_SIMULATION_SANITIZER_CONFIGS "${config_name}")
    unset(_prj_san_upper)
endmacro()

# ---------------------------------------------------------------------------
# Families: each one registers its own configuration type, and its flags apply
# only to that configuration, so several families can share one build tree.
# ---------------------------------------------------------------------------
function(_universe_simulation_normalize_sanitizer_token token out_var)
    string(TOUPPER "${token}" _u)
    string(REPLACE "-" "" _u "${_u}")
    string(REPLACE "_" "" _u "${_u}")
    string(REPLACE "SANITIZER" "" _u "${_u}")
    if(_u STREQUAL "ADDRESS" OR _u STREQUAL "ASAN")
        set(${out_var}
            Address
            PARENT_SCOPE)
    elseif(_u STREQUAL "THREAD" OR _u STREQUAL "TSAN")
        set(${out_var}
            Thread
            PARENT_SCOPE)
    elseif(_u STREQUAL "UNDEFINED" OR _u STREQUAL "UBSAN")
        set(${out_var}
            Undefined
            PARENT_SCOPE)
    elseif(_u STREQUAL "AUTO")
        set(${out_var}
            Auto
            PARENT_SCOPE)
    elseif(_u STREQUAL "REALTIME" OR _u STREQUAL "RTSAN")
        set(${out_var}
            Realtime
            PARENT_SCOPE)
    else()
        set(${out_var}
            ""
            PARENT_SCOPE)
    endif()
endfunction()

string(REPLACE "," ";" _prj_san_tokens "${UNIVERSE_SIMULATION_SANITIZER}")
set(_prj_san_families "")
foreach(_prj_san_token IN LISTS _prj_san_tokens)
    _universe_simulation_normalize_sanitizer_token("${_prj_san_token}" _prj_san_family)
    if(NOT _prj_san_family)
        message(
            FATAL_ERROR
                "UNIVERSE_SIMULATION_SANITIZER='${UNIVERSE_SIMULATION_SANITIZER}' has '${_prj_san_token}', "
                "which is not one of: AUTO, Address, Thread, Undefined, Realtime.")
    endif()
    list(APPEND _prj_san_families "${_prj_san_family}")
endforeach()
list(REMOVE_DUPLICATES _prj_san_families)

foreach(_prj_san_family IN LISTS _prj_san_families)
    include("${CMAKE_CURRENT_LIST_DIR}/sanitizers/${_prj_san_family}.cmake")
endforeach()
unset(_prj_san_tokens)
unset(_prj_san_token)
unset(_prj_san_families)
unset(_prj_san_family)

set(UNIVERSE_SIMULATION_SANITIZER_CONFIGS
    "${UNIVERSE_SIMULATION_SANITIZER_CONFIGS}"
    CACHE INTERNAL "Registered sanitizer configuration type names" FORCE)

if(CMAKE_BUILD_TYPE)
    set(_prj_type_strings Debug Release RelWithDebInfo MinSizeRel)
    list(APPEND _prj_type_strings ${UNIVERSE_SIMULATION_SANITIZER_CONFIGS})
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS ${_prj_type_strings})
    unset(_prj_type_strings)
endif()


if(UNIVERSE_SIMULATION_SANITIZER_CONFIGS)
    list(GET UNIVERSE_SIMULATION_SANITIZER_CONFIGS 0 _prj_san_cfg)
    message(STATUS "sanitizers: extra build type: ${_prj_san_cfg}")
    if(NOT CMAKE_CONFIGURATION_TYPES)
        message(
            STATUS
                "sanitizers: single-config — cmake -DCMAKE_BUILD_TYPE=${_prj_san_cfg}"
        )
    else()
        message(
            STATUS
                "sanitizers: multi-config  — cmake --build --config ${_prj_san_cfg}")
    endif()
    unset(_prj_san_cfg)
endif()
