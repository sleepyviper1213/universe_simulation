include_guard(GLOBAL)

# Clang 22 rejects every mp-units quantity that has a quantity specification,
# such as physics::Radius (https://github.com/llvm/llvm-project/issues/175831).
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 23)
    if(APPLE)
        set(_prj_clang_help
            "  brew upgrade llvm\n"
            "or name the directory of another LLVM, the one that holds bin/clang++:\n"
            "  export HOMEBREW_LLVM_PREFIX=/path/to/llvm\n")
    else()
        set(_prj_clang_help
            "  export PATH=/path/to/llvm/bin:$PATH\n")
    endif()
    message(FATAL_ERROR
        "Clang 23 or newer is needed; this is ${CMAKE_CXX_COMPILER_VERSION} "
        "(${CMAKE_CXX_COMPILER}). Install a newer one:\n"
        ${_prj_clang_help}
        "Then configure again with --fresh, in the same terminal.")
endif()

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------

option(UNIVERSE_SIMULATION_BUILD_TESTS "Build the unit tests and fuzz harnesses" ${PROJECT_IS_TOP_LEVEL})
option(UNIVERSE_SIMULATION_BUILD_BENCHMARKS "Build the benchmarks" ${PROJECT_IS_TOP_LEVEL})
# The application draws with Metal, so other platforms build the libraries and
# their tests only.
if(APPLE AND PROJECT_IS_TOP_LEVEL)
    set(_prj_build_app ON)
else()
    set(_prj_build_app OFF)
endif()
option(UNIVERSE_SIMULATION_BUILD_APP "Build the application (macOS only; needs Qt 6 and Xcode)" ${_prj_build_app})
unset(_prj_build_app)
if(UNIVERSE_SIMULATION_BUILD_APP AND NOT APPLE)
    message(FATAL_ERROR "UNIVERSE_SIMULATION_BUILD_APP needs macOS: the renderer uses Metal")
endif()
option(UNIVERSE_SIMULATION_INSTALL "Generate the install and package targets" ${PROJECT_IS_TOP_LEVEL})
option(UNIVERSE_SIMULATION_ENABLE_CCACHE
       "Use ccache as the compiler launcher when found" ${PROJECT_IS_TOP_LEVEL})
option(UNIVERSE_SIMULATION_ENABLE_IPO
       "Enable IPO/LTO on the Release configuration (still gated by check_ipo_supported)"
       ${PROJECT_IS_TOP_LEVEL})
option(UNIVERSE_SIMULATION_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
# The environment can set it too: a workflow preset takes no -D flag, which is
# how CI turns it on. It wins over the preset's value.
if(DEFINED ENV{UNIVERSE_SIMULATION_WARNINGS_AS_ERRORS})
    set(UNIVERSE_SIMULATION_WARNINGS_AS_ERRORS "$ENV{UNIVERSE_SIMULATION_WARNINGS_AS_ERRORS}")
endif()
option(UNIVERSE_SIMULATION_ENABLE_COVERAGE "Instrument for coverage reporting" OFF)
option(UNIVERSE_SIMULATION_ENABLE_CLANG_TIDY "Run clang-tidy while compiling" OFF)
option(UNIVERSE_SIMULATION_ENABLE_CPPCHECK "Run cppcheck while compiling" OFF)
option(UNIVERSE_SIMULATION_BUILD_FUZZERS
       "Link test/fuzz with libFuzzer and instrument the code for it and UBSan (Clang only)" OFF)
option(UNIVERSE_SIMULATION_WARN_UNSAFE_BUFFERS
       "Enable Clang -Wunsafe-buffer-usage (noisy; never promoted to error)" OFF)

# ON / fast enable hardening with libc++'s fast mode. It does not undefine
# NDEBUG: a raw assert() stays compiled out of a configuration that defines it.
# See Hardening.cmake. Measure before shipping a hot path with or without it.
set(UNIVERSE_SIMULATION_HARDENING
    "ON"
    CACHE STRING "Hardening level: OFF | ON | none | fast | extensive | debug")
set_property(CACHE UNIVERSE_SIMULATION_HARDENING PROPERTY STRINGS OFF ON none fast extensive debug)

option(UNIVERSE_SIMULATION_HARDENING_UBSAN_TRAP
       "Trap on undefined behaviour in configurations that run no sanitizer (Clang/GCC; costs speed)" OFF)

# AUTO builds Debug and RelWithDebInfo with ASan+UBSan, for top-level GCC/Clang
# builds when a link probe shows them working (cmake/sanitizers/Auto.cmake).
# The other values register configurations of their own and can follow AUTO in a
# list (AUTO;Thread). TSan cannot share a binary with ASan.
set(UNIVERSE_SIMULATION_SANITIZER
    "AUTO"
    CACHE STRING
          "Which sanitizer configs to register (';'-separated): AUTO | OFF | Address | Thread | Undefined | Realtime")
set_property(CACHE UNIVERSE_SIMULATION_SANITIZER PROPERTY STRINGS AUTO OFF Address Thread Undefined Realtime)

# ---------------------------------------------------------------------------
# Language / visibility / build type
# ---------------------------------------------------------------------------

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR
        "In-source builds are not allowed. Delete CMakeCache.txt and CMakeFiles, "
        "then use a preset (cmake --list-presets) or: cmake -S . -B build")
endif()

if(PROJECT_IS_TOP_LEVEL
   AND NOT CMAKE_CONFIGURATION_TYPES
   AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE
        Release
        CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
    set(CMAKE_COLOR_DIAGNOSTICS ON)
endif()

# <windows.h> defines min() and max() macros that break std::min and std::max.
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

# The dependencies are static on MinGW (x64-mingw-static); link GCC's runtime
# statically too. Otherwise a program loads the first libstdc++-6.dll on PATH,
# which in Git Bash is Git's older one, and does not start (0xc0000139).
if(MINGW)
    add_link_options(-static)
endif()

include(${CMAKE_CURRENT_LIST_DIR}/CCache.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Linker.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/InterProceduralOptimisation.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Sanitizers.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/StaticAnalyzers.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Warnings.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Hardening.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Coverage.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Fuzzing.cmake)
