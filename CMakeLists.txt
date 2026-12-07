cmake_minimum_required(VERSION 3.25)
project(YPlayer VERSION 0.1.0 DESCRIPTION "High-performance video player" LANGUAGES CXX)

# ADR-020: MSVC on Windows, AppleClang on macOS, GCC or Clang on Linux.
if(WIN32 AND NOT MSVC)
  message(FATAL_ERROR "On Windows Y-Player builds with MSVC only (context/DECISIONS.md ADR-020)")
elseif(NOT WIN32 AND NOT CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
  message(FATAL_ERROR "Unsupported compiler ${CMAKE_CXX_COMPILER_ID} (context/DECISIONS.md ADR-020)")
endif()
if(APPLE)
  enable_language(OBJCXX)  # platform/mac/*.mm (Cocoa, Metal, LaunchServices)
endif()

option(YP_BUILD_TESTS "Build unit tests" ON)
option(YP_CLANG_TIDY "Run clang-tidy on project sources (warnings are errors)" OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()

include(cmake/YpTargetDefaults.cmake)
include(cmake/Libmpv.cmake)

add_subdirectory(core)
add_subdirectory(engine/mpv)
add_subdirectory(platform)
add_subdirectory(ui)
add_subdirectory(app)

if(YP_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
