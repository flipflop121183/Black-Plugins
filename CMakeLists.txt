cmake_minimum_required(VERSION 3.22)
project(BlackPlugins VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Build only the JUCE-free DSP core and its tests (fast; no JUCE download).
option(BLK73_TESTS_ONLY "Build only the DSP tests" OFF)

enable_testing()

if(NOT BLK73_TESTS_ONLY)
    include(FetchContent)
    # Same JUCE pin as Zeus. Bump deliberately.
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

add_subdirectory(blk73)
