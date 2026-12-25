# my_project

A C++23 project template built on CMake presets and vcpkg. It comes with warnings,
hardening, sanitizers, static analysis, coverage, unit tests, fuzzing and benchmarks
already wired up, around a small example: a library that parses integers and an
application that uses it.

## Start a project from this template

Click **Use this template** on GitHub, clone the new repository, then rename the
project once, before the first build:

```sh
python scripts/init.py order_book --author "Ada Lovelace" --description "An order book"
```

The name must be `snake_case`. The script replaces `my_project` and `MY_PROJECT` in
every file, this one included, and then deletes itself. `--author` updates `LICENSE`
and `--description` updates `CMakeLists.txt`; both are optional. Afterwards, delete
this section.

## Requirements

- CMake 3.30 or newer (4.2 or newer for the Visual Studio 2026 generator)
- [vcpkg](https://github.com/microsoft/vcpkg), with `VCPKG_ROOT` set to its directory
- A C++23 compiler, from the table below
- Ninja, except with MSVC
- Optional: ccache, clang-tidy, cppcheck, gcovr

vcpkg builds the dependencies listed in [vcpkg.json](vcpkg.json) during the first
configure, so that one takes longer.

## Build and test

A workflow preset configures, builds and runs the tests in one command:

```sh
cmake --workflow --preset x86_64-linux-gnu-gcc-debug
```

Preset names are `<toolchain>-<variant>`:

| Toolchain | Platform | Variants besides `debug`, `release`, `relwithdebinfo` |
| --- | --- | --- |
| `x86_64-linux-gnu-gcc` | Linux, GCC | `tsan`, `ubsan`, `coverage`, `analysis` |
| `x86_64-linux-gnu-clang` | Linux, Clang | `tsan`, `ubsan`, `rtsan`, `coverage`, `analysis`, `fuzz` |
| `aarch64-apple-darwin-llvm` | macOS arm64, Homebrew LLVM | `tsan`, `ubsan`, `rtsan`, `coverage`, `analysis` |
| `x86_64-pc-windows-msvc-cl` | Windows, Visual Studio 2026 | `asan` |
| `x86_64-w64-mingw32-gcc` | Windows, MinGW GCC | `coverage`, `analysis` |

- On Linux and macOS, `debug` and `relwithdebinfo` run with AddressSanitizer and
  UndefinedBehaviorSanitizer.
- `analysis` runs clang-tidy and cppcheck while compiling. It runs no tests.
- `cmake --list-presets=workflow` lists the presets available on your machine.

Build trees go to `build/<configure preset>/`.

## Fuzzing

The harnesses in `test/fuzz` need Linux and Clang to generate new inputs:

```sh
cmake --workflow --preset x86_64-linux-gnu-clang-fuzz
scripts/fuzz.sh 60   # seconds per harness
```

Crashing inputs are written to `fuzz-artifacts/`. Add them to
`test/fuzz/corpus/<harness>/`: the regular tests replay that corpus with every toolchain.

## Layout

```
src/core/      library, depends on nothing else in the tree
src/app/       command-line application, uses core
test/unit/     Catch2 tests, mirroring src/
test/fuzz/     fuzz harnesses and their corpus
benchmark/     Google Benchmark, mirroring src/
cmake/         build modules, presets, toolchains and vcpkg triplets
scripts/       fuzzing and CI helpers
```

Includes are rooted at `src/`, for example `#include "core/utils/parse_integer.hpp"`.
`scripts/ci/check_layering.sh` fails if a module includes one above it; list new
modules there.

## CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `MY_PROJECT_BUILD_TESTS` | `ON` | Build the unit tests and fuzz harnesses |
| `MY_PROJECT_BUILD_BENCHMARKS` | `ON` | Build the benchmarks |
| `MY_PROJECT_INSTALL` | `ON` | Generate the install and package targets |
| `MY_PROJECT_WARNINGS_AS_ERRORS` | `OFF` | Can also be set as an environment variable |
| `MY_PROJECT_HARDENING` | `ON` | `OFF`, `ON`, `none`, `fast`, `extensive` or `debug` |
| `MY_PROJECT_SANITIZER` | `AUTO` | `AUTO`, `OFF`, `Address`, `Thread`, `Undefined` or `Realtime` |

The first three default to `OFF` when the project is a subdirectory of another one.
The full list is in [cmake/ProjectOptions.cmake](cmake/ProjectOptions.cmake).

## Use the library from another project

Once installed with `cmake --install`:

```cmake
find_package(my_project CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE my_project::core)
```

## License

[MIT](LICENSE)
