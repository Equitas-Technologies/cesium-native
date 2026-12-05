set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME visionOS)
set(VCPKG_OSX_ARCHITECTURES arm64)
set(VCPKG_OSX_SYSROOT xrsimulator)
# The pinned vcpkg make helper does not expand CMake's visionOS deployment
# flag template. Pass the complete Clang target to CMake and make ports.
set(VCPKG_C_FLAGS "--target=arm64-apple-xros1.0-simulator")
set(VCPKG_CXX_FLAGS "${VCPKG_C_FLAGS}")
set(VCPKG_LINKER_FLAGS "${VCPKG_C_FLAGS}")
