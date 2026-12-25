include_guard(GLOBAL)
include(CheckLinkerFlag)

# Linker *selection* only. ELF hardening flags (-z relro/now/noexecstack)
# live in cmake/Hardening.cmake so UNIVERSE_SIMULATION_LINKER=DEFAULT still hardens.

set(UNIVERSE_SIMULATION_LINKER "AUTO" CACHE STRING
    "Linker selection: AUTO, DEFAULT, LLD, MOLD, BFD")
set_property(CACHE UNIVERSE_SIMULATION_LINKER PROPERTY STRINGS AUTO DEFAULT LLD MOLD BFD)

if(NOT UNIVERSE_SIMULATION_LINKER MATCHES "^(AUTO|DEFAULT|LLD|MOLD|BFD)$")
    message(FATAL_ERROR
            "UNIVERSE_SIMULATION_LINKER='${UNIVERSE_SIMULATION_LINKER}' is not one of "
            "AUTO, DEFAULT, LLD, MOLD, BFD.")
endif()

# CMAKE_LINKER_TYPE is 3.29+. Before that, fall back to -fuse-ld=.
macro(_universe_simulation_apply_linker kind)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.29)
        set(CMAKE_LINKER_TYPE "${kind}")
    else()
        add_link_options("${UNIVERSE_SIMULATION_LINKER_FLAG_${kind}}")
    endif()
    message(STATUS "linker: ${kind} (${UNIVERSE_SIMULATION_LINKER_FLAG_${kind}})")
endmacro()

if(UNIVERSE_SIMULATION_LINKER STREQUAL "DEFAULT")
    message(STATUS "linker: toolchain default, untouched (UNIVERSE_SIMULATION_LINKER=DEFAULT)")
    return()
endif()

if(MSVC)
    if(UNIVERSE_SIMULATION_LINKER STREQUAL "LLD")
        find_program(UNIVERSE_SIMULATION_LLD_LINK NAMES lld-link lld-link.exe)
        mark_as_advanced(UNIVERSE_SIMULATION_LLD_LINK)
        if(UNIVERSE_SIMULATION_LLD_LINK)
            if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.29)
                set(CMAKE_LINKER_TYPE LLD)
            else()
                set(CMAKE_LINKER "${UNIVERSE_SIMULATION_LLD_LINK}")
                message(WARNING
                    "linker: CMake < 3.29; set CMAKE_LINKER=${UNIVERSE_SIMULATION_LLD_LINK}. "
                    "Prefer CMake 3.29+ CMAKE_LINKER_TYPE=LLD.")
            endif()
            message(STATUS "linker: lld-link (${UNIVERSE_SIMULATION_LLD_LINK})")
            return()
        endif()
        message(WARNING
                "linker: lld-link NOT found on PATH — falling back to link.exe. "
                "Install LLVM for Windows and re-configure.")
    elseif(NOT UNIVERSE_SIMULATION_LINKER STREQUAL "AUTO")
        message(WARNING
                "linker: ${UNIVERSE_SIMULATION_LINKER} does not target PE/COFF — "
                "falling back to link.exe.")
    endif()
    if(MSVC_VERSION LESS 1950)
        add_link_options("$<$<CONFIG:Debug>:/DEBUG:FASTLINK>")
        message(STATUS "linker: link.exe, /DEBUG:FASTLINK on Debug "
                "(-D UNIVERSE_SIMULATION_LINKER=LLD switches to lld-link)")
    else()
        message(STATUS
                "linker: link.exe — /DEBUG:FASTLINK dropped by MSVC "
                "${MSVC_VERSION} (LNK4315), so Debug links with /DEBUG:FULL. "
                "-D UNIVERSE_SIMULATION_LINKER=LLD switches to lld-link")
    endif()
    return()
endif()

set(UNIVERSE_SIMULATION_LINKER_FLAG_LLD "-fuse-ld=lld")
set(UNIVERSE_SIMULATION_LINKER_FLAG_MOLD "-fuse-ld=mold")
set(UNIVERSE_SIMULATION_LINKER_FLAG_BFD "-fuse-ld=bfd")

set(_prj_candidates ${UNIVERSE_SIMULATION_LINKER})
if(UNIVERSE_SIMULATION_LINKER STREQUAL "AUTO")
    if(APPLE)
        message(STATUS "linker: toolchain default, untouched — ld-prime is "
                "already parallel (-D UNIVERSE_SIMULATION_LINKER=LLD overrides)")
        return()
    elseif(WIN32)
        set(_prj_candidates LLD)
    else()
        set(_prj_candidates MOLD LLD)
    endif()
endif()

if(WIN32 AND "MOLD" IN_LIST _prj_candidates)
    list(REMOVE_ITEM _prj_candidates MOLD)
    if(NOT _prj_candidates)
        message(WARNING
                "linker: mold does not target PE/COFF — linking with the "
                "toolchain default. Use -D UNIVERSE_SIMULATION_LINKER=LLD on Windows.")
        return()
    endif()
    message(WARNING "linker: mold does not target PE/COFF; ignoring MOLD.")
endif()

foreach(_prj_candidate IN LISTS _prj_candidates)
    check_linker_flag(CXX "${UNIVERSE_SIMULATION_LINKER_FLAG_${_prj_candidate}}"
            UNIVERSE_SIMULATION_HAS_LINKER_${_prj_candidate})
    if(UNIVERSE_SIMULATION_HAS_LINKER_${_prj_candidate})
        _universe_simulation_apply_linker(${_prj_candidate})
        return()
    endif()
endforeach()

if(UNIVERSE_SIMULATION_LINKER STREQUAL "AUTO")
    set(_prj_level STATUS)
else()
    set(_prj_level WARNING)
endif()
message(${_prj_level}
        "linker: none of '${_prj_candidates}' is usable by ${CMAKE_CXX_COMPILER_ID} "
        "— linking with the toolchain default. Install LLVM (ld.lld) or mold and "
        "put it on the PATH the configure step sees (restart the IDE after "
        "changing PATH), then re-configure.")
