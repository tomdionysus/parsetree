#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# A consumer of the installed package: it must find parsetree by find_package and build against
# the installed headers alone.
cmake_minimum_required(VERSION 3.24)
project(parsetree_package_consumer LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(parsetree ${PARSETREE_EXPECTED_VERSION} CONFIG REQUIRED COMPONENTS json)
add_executable(consumer consumer.cpp)
target_link_libraries(consumer PRIVATE parsetree::parsetree parsetree::json)
