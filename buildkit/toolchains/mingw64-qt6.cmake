# mingw64-qt6.cmake
# Linux-hosted MinGW-w64 cross-compilation toolchain for Fedora Qt6 packages

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

set(MINGW64_ROOT "/usr/x86_64-w64-mingw32/sys-root/mingw")

# Use CMAKE_FIND_ROOT_PATH (NOT CMAKE_SYSROOT) so Fedora's MinGW GCC locates crt2.o properly
set(CMAKE_FIND_ROOT_PATH "${MINGW64_ROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

list(APPEND CMAKE_PREFIX_PATH
    "${MINGW64_ROOT}/lib/cmake"
    "${MINGW64_ROOT}/lib64/cmake"
)

set(QT_HOST_PATH "/usr" CACHE PATH "Host Qt tools path")
