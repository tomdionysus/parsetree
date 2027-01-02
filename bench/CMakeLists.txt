#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# parsetree-bench: throughput per plugin over a set of files. Built for speed, and for the portable form:
# nothing here asks for one processor's instructions.
if(PARSETREE_BUILD_BENCH)
  add_executable(parsetree-bench main.cpp)
  target_include_directories(parsetree-bench PRIVATE ${PROJECT_SOURCE_DIR})
  target_link_libraries(parsetree-bench PRIVATE parsetree parsetree_json parsetree_warnings)
endif()
# The measurement, measure.h, is tested in the one test binary, on a shipped grammar.
if(PARSETREE_BUILD_TESTING)
  target_sources(parsetree_tests PRIVATE bench_test.cpp)
  target_include_directories(parsetree_tests PRIVATE ${PROJECT_SOURCE_DIR})
  target_link_libraries(parsetree_tests PRIVATE parsetree_json)
endif()
