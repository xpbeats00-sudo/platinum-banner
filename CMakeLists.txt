cmake_minimum_required(VERSION 3.24)

project(PlatinumBanner
    VERSION 0.1.0
    DESCRIPTION "Native Windows runtime for Destiny 1 preservation research"
    LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "Platinum Banner currently targets Windows x64 only.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(PB_BUILD_TESTS "Build automated tests" ON)

add_library(pb_options INTERFACE)
target_compile_definitions(pb_options INTERFACE
    NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pb_options INTERFACE /W4 /permissive- /utf-8 /EHsc)
endif()

add_subdirectory(src/engine)
add_subdirectory(src/assets)
add_subdirectory(src/persistence)
add_subdirectory(src/gameplay)
add_subdirectory(src/platform)
add_subdirectory(src/renderer)
add_subdirectory(src/audio)
add_subdirectory(src/native)
add_subdirectory(src/launcher)

if(PB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/native)
endif()
