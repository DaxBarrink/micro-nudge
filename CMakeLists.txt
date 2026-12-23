cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
project(micro-nudge VERSION 0.1.0)

file(GLOB SOURCES src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Define GEODE_SDK.")
endif()
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

CPMAddPackage(
    NAME slc
    GITHUB_REPOSITORY silicate-bot/slc
    GIT_TAG main
    DOWNLOAD_ONLY YES
)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${slc_SOURCE_DIR}/include
)

setup_geode_mod(${PROJECT_NAME})
