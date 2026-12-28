# Homebrew LLVM toolchain for Apple Silicon.
#
# Pins the C/C++ compiler to Homebrew's LLVM and links against *its* libc++ /
# libunwind rather than AppleClang's, so C++23 library features (std::expected,
# ranges) and the standard-library ABI are the same across the project and its
# vcpkg dependencies. AppleClang's libc++ lags upstream LLVM.
#
# This file is chainloaded by vcpkg (VCPKG_CHAINLOAD_TOOLCHAIN_FILE), so both the
# ports and the project itself build with the same compiler + stdlib.
#
# To use another Clang, name it when configuring with --fresh:
#   -D CMAKE_CXX_COMPILER=/path/to/llvm/bin/clang++
# or in the environment, as CXX. The C compiler is the clang next to it.

if(NOT CMAKE_CXX_COMPILER)
    if(DEFINED ENV{CXX})
        set(CMAKE_CXX_COMPILER "$ENV{CXX}")
    else()
        set(CMAKE_CXX_COMPILER "/opt/homebrew/opt/llvm/bin/clang++")
    endif()
endif()
cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH _llvm_prefix)
set(CMAKE_C_COMPILER "${_llvm_prefix}/clang")
cmake_path(GET _llvm_prefix PARENT_PATH _llvm_prefix)

# vcpkg hands no -D on to the ports it builds, but this configure starts it, so
# they find the same compiler in the environment.
set(ENV{CXX} "${CMAKE_CXX_COMPILER}")

# Use the LLVM toolchain's own libc++ / libunwind and bake an rpath so binaries
# find them at run time. Mirrors the `brew info llvm` caveats.
#
# libunwind too, though libSystem carries an unwinder of its own: Homebrew's
# libc++abi links @rpath/libunwind.1.dylib, so exceptions are unwound by it
# whatever this file says. Linking it here binds the binary's own _Unwind_*
# calls to the same copy. The one place the two still meet is
# __gcc_personality_v0, which only libSystem provides; see
# cmake/sanitizers/Thread.cmake for the one user of it.
if(EXISTS "${_llvm_prefix}/lib/c++")
    set(_hb_llvm_link
        "-L${_llvm_prefix}/lib/c++ -Wl,-rpath,${_llvm_prefix}/lib/c++ \
-L${_llvm_prefix}/lib/unwind -lunwind")
elseif(_llvm_prefix MATCHES "^/usr$|\\.xctoolchain/usr$")
    # Apple's compiler links the system's libc++ by itself.
    set(_hb_llvm_link "")
else()
    # A release from llvm.org keeps every library in lib/. Its clang also does
    # not know where the SDK is, which Homebrew's is configured with.
    #
    # Its libc++ does not re-export libc++abi (operator new, __cxa_throw), so
    # that is linked by name. lld, because Apple's ld from Xcode 14 ends up with
    # this libc++ instead of the system's and aborts on the missing symbols.
    set(_hb_llvm_link
        "-fuse-ld=lld -L${_llvm_prefix}/lib \
-Wl,-rpath,${_llvm_prefix}/lib -lc++abi -lunwind")
    if(NOT CMAKE_OSX_SYSROOT)
        set(CMAKE_OSX_SYSROOT macosx CACHE STRING "SDK, by the name xcrun knows it")
    endif()
endif()
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_hb_llvm_link}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_hb_llvm_link}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_hb_llvm_link}")
unset(_hb_llvm_link)
unset(_llvm_prefix)
set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_PROCESSOR "arm64" CACHE STRING "" FORCE)
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)

# Chainloading replaces vcpkg's own macOS toolchain, which is what applies the
# triplet's VCPKG_C_FLAGS / VCPKG_CXX_FLAGS to ports. Apply them here (vcpkg
# passes them as -D only when building a port; the project itself has none).
if(VCPKG_C_FLAGS)
    string(APPEND CMAKE_C_FLAGS_INIT " ${VCPKG_C_FLAGS}")
endif()
if(VCPKG_CXX_FLAGS)
    string(APPEND CMAKE_CXX_FLAGS_INIT " ${VCPKG_CXX_FLAGS}")
endif()
