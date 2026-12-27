cmake_minimum_required(VERSION 3.25)

# The Windows Qt kit uses MinGW. Linux and macOS use vcpkg's native static triplets.
if(CMAKE_HOST_WIN32)
    set(VCPKG_TARGET_TRIPLET x64-mingw-static-release CACHE STRING "vcpkg target triplet")
    set(VCPKG_HOST_TRIPLET "${VCPKG_TARGET_TRIPLET}" CACHE STRING "vcpkg host triplet")
endif()
option(ALCOR_BUILD_EXTENSIONS "Build the bundled viewer extensions" ON)
if(ALCOR_BUILD_EXTENSIONS)
    list(APPEND VCPKG_MANIFEST_FEATURES ff-toolkit)
endif()
project(Alcor-Viewer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
option(BUILD_TESTING "Build the viewer tests and probe extensions" OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Concurrent Multimedia LinguistTools)
find_package(WebP CONFIG REQUIRED)
find_package(libavif CONFIG REQUIRED)
qt_standard_project_setup(REQUIRES 6.8 I18N_SOURCE_LANGUAGE en I18N_TRANSLATED_LANGUAGES zh_CN zh_TW ja)

add_subdirectory(sdk)
add_subdirectory(src)
include(cmake/Packaging.cmake)

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
