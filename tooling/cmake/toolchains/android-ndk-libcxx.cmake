# Clang and libc++ of the Android NDK, built from a Windows or a Linux machine. The NDK carries a libc++ of its own, linked
# statically (c++_static) like libc++ on Linux and macOS, so the package needs no C++ runtime beside it. The project is
# written in C++26: the NDK must bring a libc++ that has what it uses (std::print, std::ranges::to, std::views::zip,
# floating-point std::from_chars), which NDK r29 (Clang 21) does. Shared by the engine and by the arm64-android-libcxx
# triplet.

# The NDK: DWE_ANDROID_NDK, then ANDROID_NDK_HOME, then the newest one of the Android SDK (ANDROID_HOME or
# ANDROID_SDK_ROOT, or Android Studio's folder on Windows).
if(DEFINED ENV{DWE_ANDROID_NDK})
    set(DWE_ANDROID_NDK "$ENV{DWE_ANDROID_NDK}")
elseif(DEFINED ENV{ANDROID_NDK_HOME})
    set(DWE_ANDROID_NDK "$ENV{ANDROID_NDK_HOME}")
else()
    foreach(sdk IN ITEMS "$ENV{ANDROID_HOME}" "$ENV{ANDROID_SDK_ROOT}" "$ENV{LOCALAPPDATA}/Android/Sdk")
        if(sdk AND IS_DIRECTORY "${sdk}/ndk")
            file(GLOB ndks LIST_DIRECTORIES true "${sdk}/ndk/*")
            list(SORT ndks COMPARE NATURAL ORDER DESCENDING)
            if(ndks)
                list(GET ndks 0 DWE_ANDROID_NDK)
                break()
            endif()
        endif()
    endforeach()
endif()
# Said here, before CMake or vcpkg's compiler detection fail with a message about something else.
if(NOT DWE_ANDROID_NDK OR NOT EXISTS "${DWE_ANDROID_NDK}/build/cmake/android.toolchain.cmake")
    message(FATAL_ERROR "No Android NDK found: install NDK r29 (Android Studio's SDK Manager) and set DWE_ANDROID_NDK "
                        "or ANDROID_NDK_HOME to its folder")
endif()
# vcpkg's own Android toolchain reads it from the environment.
set(ENV{ANDROID_NDK_HOME} "${DWE_ANDROID_NDK}")

if(DEFINED VCPKG_TARGET_ARCHITECTURE)
    # A vcpkg port (the arm64-android-libcxx triplet). This is what vcpkg's own scripts/toolchains/android.cmake does,
    # written here because vcpkg does not pass VCPKG_ROOT to the process that builds a port, so that file cannot be
    # found from here. The ABI comes from the triplet (VCPKG_CMAKE_CONFIGURE_OPTIONS) and the API level from its
    # VCPKG_CMAKE_SYSTEM_VERSION.
    set(ANDROID_CPP_FEATURES "rtti exceptions" CACHE STRING "")
    set(CMAKE_SYSTEM_NAME Android CACHE STRING "")
    set(ANDROID_TOOLCHAIN clang CACHE STRING "")
    set(ANDROID_NATIVE_API_LEVEL ${CMAKE_SYSTEM_VERSION} CACHE STRING "")
    set(ANDROID_PLATFORM android-${CMAKE_SYSTEM_VERSION} CACHE STRING "")
    set(ANDROID_STL c++_static CACHE STRING "")
    include("${DWE_ANDROID_NDK}/build/cmake/android.toolchain.cmake")
    # The assembly of the ports (the NEON code of aom) is built with the NDK's Clang: some of them (aom) otherwise look
    # for a plain `as`, which the NDK has no copy of.
    if(CMAKE_HOST_WIN32)
        set(dwe_ndk_clang "${DWE_ANDROID_NDK}/toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe")
    else()
        set(dwe_ndk_clang "${DWE_ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/clang")
    endif()
    set(CMAKE_ASM_COMPILER "${dwe_ndk_clang}" CACHE FILEPATH "")
    # find_library must ignore the host's libraries.
    if(ANDROID_TOOLCHAIN_ROOT AND EXISTS "${ANDROID_TOOLCHAIN_ROOT}/lib")
        list(APPEND CMAKE_SYSTEM_IGNORE_PATH "${ANDROID_TOOLCHAIN_ROOT}/lib")
    endif()
    # The flags vcpkg passes through the triplet (VCPKG_C_FLAGS...), which reach the try-compile projects too.
    list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES VCPKG_CRT_LINKAGE VCPKG_TARGET_ARCHITECTURE VCPKG_C_FLAGS
         VCPKG_CXX_FLAGS VCPKG_C_FLAGS_RELEASE VCPKG_CXX_FLAGS_RELEASE VCPKG_LINKER_FLAGS VCPKG_LINKER_FLAGS_RELEASE)
    string(APPEND CMAKE_C_FLAGS " -fPIC ${VCPKG_C_FLAGS}")
    string(APPEND CMAKE_CXX_FLAGS " -fPIC ${VCPKG_CXX_FLAGS}")
    string(APPEND CMAKE_C_FLAGS_RELEASE " ${VCPKG_C_FLAGS_RELEASE}")
    string(APPEND CMAKE_CXX_FLAGS_RELEASE " ${VCPKG_CXX_FLAGS_RELEASE}")
    foreach(kind IN ITEMS MODULE SHARED EXE)
        string(APPEND CMAKE_${kind}_LINKER_FLAGS " ${VCPKG_LINKER_FLAGS}")
        string(APPEND CMAKE_${kind}_LINKER_FLAGS_RELEASE " ${VCPKG_LINKER_FLAGS_RELEASE}")
    endforeach()
else()
    # The engine's own build has no triplet: the preset names the processor.
    set(ANDROID_ABI "arm64-v8a" CACHE STRING "")
    # Android 13 (API 33): the engine calls Vulkan 1.3 functions directly (vkCmdBeginRendering, ...), and the NDK's
    # libvulkan.so exports them from this level on.
    set(ANDROID_PLATFORM "android-33" CACHE STRING "")
    set(ANDROID_STL "c++_static" CACHE STRING "")
    include("${DWE_ANDROID_NDK}/build/cmake/android.toolchain.cmake")
endif()
