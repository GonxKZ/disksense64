cmake_minimum_required(VERSION 3.25)

project(DiskSense64
    VERSION 1.0.0
    DESCRIPTION "Shows what takes up the space on a disk"
    HOMEPAGE_URL https://github.com/GonxKZ/disksense64
    LANGUAGES C CXX
)

option(ENABLE_GUI "Build the window, which needs Qt 6" ON)
option(ENABLE_TESTING "Build the tests" ON)
option(ENABLE_WERROR "Stop the build on any warning" OFF)
set(ENABLE_SANITIZERS OFF CACHE STRING "OFF, address (with undefined behaviour) or thread")
set_property(CACHE ENABLE_SANITIZERS PROPERTY STRINGS OFF address thread)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

# A misspelt target stops the configuration. Otherwise it reaches the linker as -lname and fails far from its cause.
set(CMAKE_LINK_LIBRARIES_ONLY_TARGETS ON)

include(cmake/compiler.cmake)
include(cmake/subfolders.cmake)
disksense_add_subfolders(third_party)

find_package(Threads REQUIRED)
if(ENABLE_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets LinguistTools)
endif()

# Every include starts at the root: "core/scan/scanner.h"
include_directories(${PROJECT_SOURCE_DIR})

add_subdirectory(libs/chash)
add_subdirectory(libs/utils)
add_subdirectory(libs/yara)
add_subdirectory(platform)
add_subdirectory(core/index)
add_subdirectory(core/model)
add_subdirectory(core/ops)
add_subdirectory(core/safety)
add_subdirectory(core/scan)
add_subdirectory(apps/DiskSense.Cli)
if(ENABLE_GUI)
    add_subdirectory(core/gfx)
    add_subdirectory(modules/frontend)
    add_subdirectory(apps/DiskSense.Gui)
endif()

if(ENABLE_TESTING)
    enable_testing()
    include(cmake/testing.cmake)
    add_subdirectory(tests)
    disksense_add_subfolders(benchmarks)
endif()
