cmake_minimum_required(VERSION 3.25)
project(Alcor-Viewer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
option(ALCOR_BUILD_EXTENSIONS "Build the bundled viewer extensions" ON)
option(BUILD_TESTING "Build the viewer tests and probe extensions" OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Concurrent Multimedia LinguistTools)
qt_standard_project_setup(REQUIRES 6.8 I18N_SOURCE_LANGUAGE en I18N_TRANSLATED_LANGUAGES zh_CN zh_TW ja)

include(cmake/ImageCodecs.cmake)
include(cmake/Extensions.cmake)
add_subdirectory(sdk)
add_subdirectory(src)

if(ALCOR_BUILD_EXTENSIONS)
    add_subdirectory(extensions/videoframe)
    add_subdirectory(extensions/ocr)
    alcor_attach_extensions(Alcor-Viewer Videoframe ocr)
endif()

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

include(cmake/Packaging.cmake)
