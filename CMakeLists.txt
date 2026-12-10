cmake_minimum_required(VERSION 3.21)
project(MagicalCounter VERSION 1.0.0)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define the GEODE_SDK environment variable.")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(${PROJECT_NAME} SHARED ${SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE src)

# The SDK root normally sets this via cmake/Platform.cmake; set it here so
# GeodeFile.cmake can read the matching "gd" entry from mod.json.
if (WIN32)
    set(GEODE_TARGET_PLATFORM_JSON "win")
elseif (ANDROID)
    set(GEODE_TARGET_PLATFORM_JSON "android")
elseif (APPLE)
    set(GEODE_TARGET_PLATFORM_JSON "mac")
endif()

include($ENV{GEODE_SDK}/cmake/GeodeFile.cmake)
setup_geode_mod(${PROJECT_NAME})
