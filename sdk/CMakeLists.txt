cmake_minimum_required(VERSION 3.25)
project(AlcorViewerSDK VERSION 0.1.0 LANGUAGES CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(Qt6 6.8 REQUIRED COMPONENTS Gui)
add_library(SDK INTERFACE)
add_library(Alcor::SDK ALIAS SDK)
target_include_directories(SDK INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(SDK INTERFACE Qt6::Gui)
target_compile_features(SDK INTERFACE cxx_std_20)
target_compile_options(SDK INTERFACE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
include(cmake/AlcorAddPlugin.cmake)

set(package_dir ${CMAKE_INSTALL_LIBDIR}/cmake/AlcorViewerSDK)
configure_package_config_file(cmake/AlcorViewerSDKConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/AlcorViewerSDKConfig.cmake INSTALL_DESTINATION ${package_dir})
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/AlcorViewerSDKConfigVersion.cmake
    COMPATIBILITY SameMinorVersion)
install(TARGETS SDK EXPORT AlcorViewerSDKTargets COMPONENT SDK)
install(EXPORT AlcorViewerSDKTargets NAMESPACE Alcor:: DESTINATION ${package_dir} COMPONENT SDK)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT SDK)
install(FILES cmake/AlcorAddPlugin.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/AlcorViewerSDKConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/AlcorViewerSDKConfigVersion.cmake
    DESTINATION ${package_dir} COMPONENT SDK)
install(FILES ../LICENSE DESTINATION share/AlcorViewerSDK COMPONENT SDK)
