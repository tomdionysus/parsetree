#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

cmake_minimum_required(VERSION 3.24)

# One number for the repository: the library, the tag and the version header.
project(parsetree VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Executables at the top of the build tree: ./build/parsetree_tests.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(PARSETREE_BUILD_TESTING "Build parsetree_tests (GoogleTest)" OFF)
option(PARSETREE_BUILD_BENCH "Build parsetree-bench" OFF)
option(PARSETREE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# Where an install puts things; before any target names its install paths.
include(GNUInstallDirs)

# For what this project builds (the tests, the demos), never for a consumer: the library target
# does not carry it.
add_library(parsetree_warnings INTERFACE)
target_compile_options(parsetree_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
if(PARSETREE_WARNINGS_AS_ERRORS)
  target_compile_options(parsetree_warnings INTERFACE -Werror)
endif()

configure_file(parsetree/include/parsetree/version.h.in ${PROJECT_BINARY_DIR}/generated/parsetree/version.h @ONLY)

add_subdirectory(parsetree)
# The test binary is made before the plugins and the benchmark, which add their own tests to it.
if(PARSETREE_BUILD_TESTING)
  find_package(GTest 1.14 CONFIG REQUIRED)
  add_subdirectory(parsetree/test)
endif()
add_subdirectory(plugins)
add_subdirectory(bench)
