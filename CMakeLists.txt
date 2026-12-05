cmake_minimum_required(VERSION 3.22)
project(SlapItDaBass VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(SIDB_BUILD_PLUGIN "Build the JUCE plugin and standalone app" ON)
option(SIDB_BUILD_TESTS "Build the test suites" ON)

# Platform-independent DSP engine (no JUCE dependency).
add_library(sidb_dsp STATIC Source/DSP/Engine.cpp)
target_include_directories(sidb_dsp PUBLIC Source)
if(MSVC)
    target_compile_options(sidb_dsp PRIVATE /W4 /fp:fast)
else()
    target_compile_options(sidb_dsp PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(SIDB_BUILD_TESTS)
    enable_testing()
    add_executable(sidb_dsp_tests Tests/DSP/DspTests.cpp)
    target_link_libraries(sidb_dsp_tests PRIVATE sidb_dsp)
    add_test(NAME dsp COMMAND sidb_dsp_tests)
endif()

if(SIDB_BUILD_PLUGIN)
    include(cmake/Plugin.cmake)
endif()
