#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# One binary, run directly: ./build/parsetree_tests.
add_executable(parsetree_tests bench_test.cpp conformance_test.cpp docs_test.cpp engine_test.cpp ioc_check_test.cpp json_test.cpp tree_test.cpp version_test.cpp)
target_link_libraries(parsetree_tests PRIVATE parsetree parsetree_plugins parsetree_warnings GTest::gtest_main)
# The benchmark's measurement, bench/measure.h, is tested here.
target_include_directories(parsetree_tests PRIVATE ${PROJECT_SOURCE_DIR})
# The IoC check reads the library's headers where they are; the version test knows the project's number;
# the conformance test reads the suites tools/ci.sh fetch puts in build/fetched.
set(PARSETREE_FETCHED_DIR "${PROJECT_SOURCE_DIR}/build/fetched" CACHE PATH "Where the fetched conformance suites are")
target_compile_definitions(parsetree_tests PRIVATE PARSETREE_SOURCE_DIR="${PROJECT_SOURCE_DIR}" PARSETREE_EXPECTED_VERSION="${PROJECT_VERSION}"
                                                   PARSETREE_FETCHED_DIR="${PARSETREE_FETCHED_DIR}")

# The compile-time checks (the design, section 8): each source under compile_fail/ is a plugin with one
# fault, and must not build, with the fault its first line expects in the compiler's output (a check's call,
# with its opening parenthesis, so the source's own file name cannot match it); builds.cpp is
# the control and must build. They run when the build is configured, and a failure stops the configure.
set(parsetree_compile_fail builds close_with_nothing_open kind_opened_and_wrapped kind_without_a_name no_name_table no_progress no_progress_compare not_total precedence_outside_taken
                           state_not_reached table_over_255 text_not_in_the_tree writer_cannot_tell_apart)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
foreach(fault IN LISTS parsetree_compile_fail)
  set(source ${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/${fault}.cpp)
  file(STRINGS ${source} expect REGEX "^// expect: " LIMIT_COUNT 1)
  string(REPLACE "// expect: " "" expect "${expect}")
  unset(built CACHE)
  try_compile(built ${CMAKE_CURRENT_BINARY_DIR}/compile_fail/${fault} SOURCES ${source}
              CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${PROJECT_SOURCE_DIR}/parsetree/include;${PROJECT_BINARY_DIR}/generated"
              CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF OUTPUT_VARIABLE output)
  if(fault STREQUAL "builds")
    if(NOT built)
      message(FATAL_ERROR "compile_fail/builds.cpp does not build, so the compile-fail checks prove nothing:\n${output}")
    endif()
  elseif(built)
    message(FATAL_ERROR "compile_fail/${fault}.cpp builds: its fault (${expect}) is not caught")
  else()
    string(FIND "${output}" "${expect}" found)
    if(found EQUAL -1)
      message(FATAL_ERROR "compile_fail/${fault}.cpp fails, but not with \"${expect}\":\n${output}")
    endif()
  endif()
endforeach()
list(LENGTH parsetree_compile_fail count)
math(EXPR count "${count} - 1")
message(STATUS "parsetree: the compile-time checks reject each of ${count} faults")
