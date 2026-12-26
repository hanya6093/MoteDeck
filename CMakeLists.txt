cmake_minimum_required(VERSION 3.24.2)

file(REAL_PATH "${CMAKE_SOURCE_DIR}" motedeck_source_path)
file(REAL_PATH "${CMAKE_BINARY_DIR}" motedeck_binary_path)
if(CMAKE_HOST_WIN32)
    string(TOLOWER "${motedeck_source_path}" motedeck_source_path)
    string(TOLOWER "${motedeck_binary_path}" motedeck_binary_path)
endif()
if(motedeck_source_path STREQUAL motedeck_binary_path)
    message(FATAL_ERROR "Configure MoteDeck in a separate build directory with cmake -S . -B <build-directory>.")
endif()

project(MoteDeck LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
        OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
        OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "MoteDeck requires an MSVC x64 target on Windows. Select -A x64 -T v143 with Visual Studio 2022.")
endif()
if(DEFINED CMAKE_VS_PLATFORM_NAME AND NOT CMAKE_VS_PLATFORM_NAME STREQUAL "x64")
    message(FATAL_ERROR "MoteDeck requires the Visual Studio x64 platform. Select -A x64.")
endif()

include(CTest)
add_subdirectory(apps/windows/motedeck-cpp)
