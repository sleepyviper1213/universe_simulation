# Overlay of vcpkg's community x64-mingw-static triplet, for the x86_64-w64-mingw32-gcc
# preset (VCPKG_OVERLAY_TRIPLETS points at this directory).
# If a port fails with "file too big", set VCPKG_CXX_FLAGS to -Wa,-mbig-obj for it.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_ENV_PASSTHROUGH_UNTRACKED PATH)

set(VCPKG_CMAKE_SYSTEM_NAME MinGW)
