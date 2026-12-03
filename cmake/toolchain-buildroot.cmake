# Cross-compile with the compiler and libraries Buildroot made (ARM64).
#   cmake -S . -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-buildroot.cmake
# Other Buildroot output folder: HYLINK_BUILDROOT_OUT=/path cmake ...
if(DEFINED ENV{HYLINK_BUILDROOT_OUT})
  set(_out "$ENV{HYLINK_BUILDROOT_OUT}")
else()
  set(_out "$ENV{HOME}/hylink-out/qemu")
endif()

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER "${_out}/host/bin/aarch64-linux-gcc")
set(CMAKE_CXX_COMPILER "${_out}/host/bin/aarch64-linux-g++")

# Libraries and headers: only the board's. Programs (such as pkg-config): only the laptop's.
# Buildroot's own pkg-config already looks in the board's folder.
set(CMAKE_FIND_ROOT_PATH "${_out}/staging")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(PKG_CONFIG_EXECUTABLE "${_out}/host/bin/pkg-config" CACHE FILEPATH "")
