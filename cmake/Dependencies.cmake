include(FetchContent)

# DOWNLOAD_EXTRACT_TIMESTAMP exists from CMake 3.24; CMake 3.22 (Ubuntu 22.04, Linux release builds)
# would read it as a second URL.
set(SPACE_JSON_TIMESTAMP_OPTION)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24)
  set(SPACE_JSON_TIMESTAMP_OPTION DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
endif()
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  ${SPACE_JSON_TIMESTAMP_OPTION})
FetchContent_MakeAvailable(nlohmann_json)

if(SPACE_BUILD_TESTS)
  # Catch2 v3.5.4, amalgamated build vendored in third_party/ (Boost Software License 1.0).
  add_library(catch2_amalgamated STATIC ${CMAKE_SOURCE_DIR}/third_party/catch2/catch_amalgamated.cpp)
  target_include_directories(catch2_amalgamated PUBLIC ${CMAKE_SOURCE_DIR}/third_party/catch2)
  target_compile_features(catch2_amalgamated PUBLIC cxx_std_20)
endif()
