cmake_minimum_required(VERSION 3.25)

project(husmo
    VERSION 0.1.0
    DESCRIPTION "A simple packet analyzer"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(HUSMO_BUILD_TESTS "Build the unit tests" ON)
option(HUSMO_BUILD_GUI "Build the Qt user interface" ON)
option(HUSMO_ENABLE_ASAN "Build everything with AddressSanitizer" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)

add_subdirectory(core)
add_subdirectory(capture)
add_subdirectory(cli)
if(HUSMO_BUILD_GUI)
    add_subdirectory(gui)
endif()

if(HUSMO_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
