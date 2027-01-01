#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# The plugins that ship with parsetree: configuration only, header-only.
add_library(parsetree_plugins INTERFACE)
add_library(parsetree::plugins ALIAS parsetree_plugins)
# Installed as parsetree::plugins, the name the build tree's alias gives it.
set_target_properties(parsetree_plugins PROPERTIES EXPORT_NAME plugins)
target_link_libraries(parsetree_plugins INTERFACE parsetree)
target_include_directories(parsetree_plugins INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

install(TARGETS parsetree_plugins EXPORT parsetreeTargets)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/parsetree/plugins/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/parsetree/plugins FILES_MATCHING PATTERN "*.h")
