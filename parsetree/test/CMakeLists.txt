#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# One binary, run directly: ./build/parsetree_tests.
add_executable(parsetree_tests engine_test.cpp ioc_check_test.cpp json_test.cpp tree_test.cpp version_test.cpp)
target_link_libraries(parsetree_tests PRIVATE parsetree parsetree_plugins parsetree_warnings GTest::gtest_main)
# The IoC check reads the library's headers where they are; the version test knows the project's number.
target_compile_definitions(parsetree_tests PRIVATE PARSETREE_SOURCE_DIR="${PROJECT_SOURCE_DIR}" PARSETREE_EXPECTED_VERSION="${PROJECT_VERSION}")
