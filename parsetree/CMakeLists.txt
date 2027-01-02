#
# Parsetree - Structured Text to Trees and Back
#
# Copyright (C) 2027 Tom Cully <mail@tomcully.com>
# Licensed under the MIT License - see LICENSE
#

# The library is its headers: an INTERFACE target, with nothing to compile or link.
add_library(parsetree INTERFACE)
add_library(parsetree::parsetree ALIAS parsetree)
target_compile_features(parsetree INTERFACE cxx_std_20)
target_include_directories(parsetree INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
                                               $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

include(CMakePackageConfigHelpers)
install(TARGETS parsetree EXPORT parsetreeTargets COMPONENT core)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/parsetree/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/parsetree COMPONENT core FILES_MATCHING PATTERN "*.h")
install(FILES ${PROJECT_BINARY_DIR}/generated/parsetree/version.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/parsetree COMPONENT core)
install(EXPORT parsetreeTargets NAMESPACE parsetree:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/parsetree COMPONENT core)
configure_package_config_file(${PROJECT_SOURCE_DIR}/cmake/parsetreeConfig.cmake.in ${PROJECT_BINARY_DIR}/parsetreeConfig.cmake
                              INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/parsetree)
# While 0.x a minor release may change anything; any later patch of the same minor is compatible.
write_basic_package_version_file(${PROJECT_BINARY_DIR}/parsetreeConfigVersion.cmake COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
install(FILES ${PROJECT_BINARY_DIR}/parsetreeConfig.cmake ${PROJECT_BINARY_DIR}/parsetreeConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/parsetree COMPONENT core)
