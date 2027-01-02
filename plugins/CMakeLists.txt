#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# The plugins that ship with parsetree: configuration only, header-only. Each is a directory of its own,
# with its own target (parsetree::<name>), install component and export file, so that a consumer installs
# and links only the ones it names. Nothing outside this directory lists them.
function(parsetree_add_plugin name)
  add_library(parsetree_${name} INTERFACE)
  add_library(parsetree::${name} ALIAS parsetree_${name})
  # Installed as parsetree::<name>, the name the build tree's alias gives it.
  set_target_properties(parsetree_${name} PROPERTIES EXPORT_NAME ${name})
  target_link_libraries(parsetree_${name} INTERFACE parsetree)
  target_include_directories(parsetree_${name} INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/${name}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
  install(TARGETS parsetree_${name} EXPORT parsetree-${name}-targets COMPONENT ${name})
  install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/${name}/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT ${name} FILES_MATCHING PATTERN "*.h")
  install(EXPORT parsetree-${name}-targets NAMESPACE parsetree:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/parsetree COMPONENT ${name})
  # The plugin's tests join the one test binary.
  if(PARSETREE_BUILD_TESTING)
    file(GLOB tests CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${name}/test/*_test.cpp)
    target_sources(parsetree_tests PRIVATE ${tests})
    target_link_libraries(parsetree_tests PRIVATE parsetree_${name})
  endif()
endfunction()

parsetree_add_plugin(c99)
parsetree_add_plugin(json)
