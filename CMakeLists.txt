# =============================================================================
#  Smart City Emergency Response System  (Data Structures Lab project)
#  C++17 backend + HTML/CSS/JS frontend served by the backend itself.
# =============================================================================
cmake_minimum_required(VERSION 3.16)
project(SmartCityEmergency VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# -----------------------------------------------------------------------------
#  Third-party single-header dependencies (pinned, reproducible versions)
#    cpp-httplib   v0.72.0  (MIT)  - HTTP server / routing
#    nlohmann/json v3.12.0  (MIT)  - JSON serialisation
#  The pinned headers are bundled in third_party/include so the project builds
#  fully offline. If that folder is missing, CMake downloads the same pinned
#  versions into the build tree at configure time.
# -----------------------------------------------------------------------------
set(HTTPLIB_VERSION "v0.72.0")
set(JSON_VERSION    "v3.12.0")
set(LOCAL_DEPS_DIR  "${CMAKE_SOURCE_DIR}/third_party/include")
if(EXISTS "${LOCAL_DEPS_DIR}/httplib.h" AND EXISTS "${LOCAL_DEPS_DIR}/nlohmann/json.hpp")
  set(DEPS_INCLUDE_DIR "${LOCAL_DEPS_DIR}")
else()
  set(DEPS_INCLUDE_DIR "${CMAKE_BINARY_DIR}/_deps/include")
endif()

function(fetch_single_header url dest)
  if(EXISTS "${dest}")
    return()
  endif()
  message(STATUS "Downloading ${url}")
  file(DOWNLOAD "${url}" "${dest}.part" STATUS _st TLS_VERIFY ON)
  list(GET _st 0 _code)
  if(NOT _code EQUAL 0)
    file(REMOVE "${dest}.part")
    message(FATAL_ERROR "Failed to download ${url}: ${_st}\n"
                        "Put the file in ${LOCAL_DEPS_DIR} to build offline.")
  endif()
  file(RENAME "${dest}.part" "${dest}")
endfunction()

fetch_single_header(
  "https://raw.githubusercontent.com/yhirose/cpp-httplib/${HTTPLIB_VERSION}/httplib.h"
  "${DEPS_INCLUDE_DIR}/httplib.h")
fetch_single_header(
  "https://raw.githubusercontent.com/nlohmann/json/${JSON_VERSION}/single_include/nlohmann/json.hpp"
  "${DEPS_INCLUDE_DIR}/nlohmann/json.hpp")

# -----------------------------------------------------------------------------
#  Common compile settings
# -----------------------------------------------------------------------------
add_library(ercs_settings INTERFACE)
target_include_directories(ercs_settings INTERFACE
  "${CMAKE_SOURCE_DIR}/backend/include"
  "${DEPS_INCLUDE_DIR}")
target_compile_definitions(ercs_settings INTERFACE
  ERCS_PROJECT_ROOT="${CMAKE_SOURCE_DIR}"
  ERCS_VERSION="${PROJECT_VERSION}")
if(WIN32)
  target_compile_definitions(ercs_settings INTERFACE
    _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(ercs_settings INTERFACE ws2_32 bcrypt)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ercs_settings INTERFACE -Wall -Wextra -Wno-unused-parameter)
  if(WIN32)
    # Static runtime so the .exe runs without MinGW DLLs on PATH.
    target_link_options(ercs_settings INTERFACE -static -static-libgcc -static-libstdc++)
  endif()
endif()
find_package(Threads REQUIRED)
target_link_libraries(ercs_settings INTERFACE Threads::Threads)

# -----------------------------------------------------------------------------
#  Core library (models, data structures, services, API) shared by the server
#  executable and the test executable.
# -----------------------------------------------------------------------------
file(GLOB_RECURSE ERCS_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_SOURCE_DIR}/backend/src/*.cpp")
add_library(ercs_core STATIC ${ERCS_CORE_SOURCES})
target_link_libraries(ercs_core PUBLIC ercs_settings)

# Server executable
add_executable(ercs_server backend/main.cpp)
target_link_libraries(ercs_server PRIVATE ercs_core)
set_target_properties(ercs_server PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Test executable
enable_testing()
file(GLOB ERCS_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/*.cpp")
add_executable(ercs_tests ${ERCS_TEST_SOURCES})
target_link_libraries(ercs_tests PRIVATE ercs_core)
set_target_properties(ercs_tests PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
add_test(NAME ercs_tests COMMAND ercs_tests)
