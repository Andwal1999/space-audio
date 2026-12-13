cmake_minimum_required(VERSION 3.22)
if(CMAKE_HOST_APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET AND "$ENV{MACOSX_DEPLOYMENT_TARGET}" STREQUAL "")
  # macOS 11 (Big Sur): first macOS with Apple Silicon (arm64) and full C++20/std::filesystem support.
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")
endif()
project(SPACE VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
# Static MSVC runtime: the installed plugin and program must not need the Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON) # engine libraries are linked into plugin shared objects

option(SPACE_BUILD_TESTS  "Build engine tests"            ON)
option(SPACE_BUILD_TOOLS  "Build spacecli"                ON)
option(SPACE_BUILD_PLUGIN "Build the JUCE plugin (stage 2b)" OFF)

include(cmake/Dependencies.cmake)

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_subdirectory(engine/core)
add_subdirectory(engine/physics)
add_subdirectory(engine/geometry)
add_subdirectory(engine/materials)
add_subdirectory(engine/acoustics)
add_subdirectory(engine/render)

if(SPACE_BUILD_TOOLS)
  add_subdirectory(tools/spacecli)
endif()

if(SPACE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(SPACE_BUILD_PLUGIN)
  add_subdirectory(products/space_reverb)
endif()
