# arm64-android built with the NDK's Clang and its libc++ (cmake/toolchains/android-ndk-libcxx.cmake), like the engine:
# static libraries and libc++ linked statically (c++_static), release only (a package build). Android 13 (API 33) is
# the oldest it runs on: the engine calls Vulkan 1.3 functions directly, and the NDK's libvulkan.so exports them from
# that level on. The features the engine needs from the GPU come from the phone's driver, and the engine checks them
# at start, as on a PC. The launcher's dwx (docs/architecture/android.md) is built with it too: one app, one API level.
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Android)
set(VCPKG_CMAKE_SYSTEM_VERSION 33)
set(VCPKG_MAKE_BUILD_TRIPLET "--host=aarch64-linux-android")
set(VCPKG_CMAKE_CONFIGURE_OPTIONS -DANDROID_ABI=arm64-v8a)
set(VCPKG_BUILD_TYPE release)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/../cmake/toolchains/android-ndk-libcxx.cmake")
# Not in a folder with a space in its path: the flag reaches the compiler unquoted and splits there. It only keeps the
# build machine's folder out of the programs, which matters for a package, built in the CI.
if(DEFINED CURRENT_BUILDTREES_DIR AND NOT CURRENT_BUILDTREES_DIR MATCHES " ")
    set(VCPKG_C_FLAGS "-ffile-prefix-map=${CURRENT_BUILDTREES_DIR}/=${PORT}/")
    set(VCPKG_CXX_FLAGS "${VCPKG_C_FLAGS}")
endif()
