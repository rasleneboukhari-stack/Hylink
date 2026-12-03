cmake_minimum_required(VERSION 3.16)
project(hylink
  VERSION 0.0.0
  DESCRIPTION "Adaptive wired/wireless redundancy on embedded Linux"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

option(HYLINK_BUILD_TESTS "Build unit tests (GoogleTest)" ON)

add_subdirectory(src/common)
add_subdirectory(src/monitor)
add_subdirectory(src/controller)
add_subdirectory(src/redundancy)
add_subdirectory(src/hylinkd)
add_subdirectory(src/tools)

if(HYLINK_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
