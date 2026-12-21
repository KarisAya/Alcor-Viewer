cmake_minimum_required(VERSION 3.25)
project(Alcor-Viewer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(CTest)
include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Concurrent Multimedia)
include(cmake/ImageCodecs.cmake)
qt_standard_project_setup()

add_subdirectory(sdk)
add_library(viewer STATIC
    src/core/directoryindex.cpp src/core/directoryindex.h
    src/media/imagereader.cpp src/media/imagereader.h
    src/media/imagequeue.cpp src/media/imagequeue.h
    src/media/framereader.cpp src/media/framereader.h
    src/media/animation.cpp src/media/animation.h
    src/media/videoplayer.cpp src/media/videoplayer.h
    src/media/mediasession.cpp src/media/mediasession.h
    src/canvas/viewport.cpp src/canvas/viewport.h
    src/canvas/canvas.cpp src/canvas/canvas.h
    src/platform/files.cpp src/platform/files.h
    src/plugins/manifest.cpp src/plugins/manifest.h
    src/plugins/pluginmanager.cpp src/plugins/pluginmanager.h
    src/ui/videocontrols.cpp src/ui/videocontrols.h
    src/ui/viewbar.cpp src/ui/viewbar.h
    src/ui/controls.cpp src/ui/controls.h
    src/ui/mainwindow.cpp src/ui/mainwindow.h src/ui/mainwindow.ui
)
target_include_directories(viewer PUBLIC src)
set_target_properties(viewer PROPERTIES AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/src/ui")
target_link_libraries(viewer PUBLIC Alcor::SDK Qt6::Widgets Qt6::Concurrent Qt6::Multimedia PRIVATE webpdemux avif)
if(WIN32)
    target_sources(viewer PRIVATE src/platform/window_win.cpp)
    target_link_libraries(viewer PRIVATE shell32)
endif()
if(MSVC)
    target_compile_options(viewer PUBLIC /utf-8)
else()
    target_compile_options(viewer PRIVATE -Wall -Wextra -Wpedantic)
endif()
qt_add_executable(Alcor-Viewer WIN32 MACOSX_BUNDLE src/app/main.cpp)
target_link_libraries(Alcor-Viewer PRIVATE viewer)
set_target_properties(Alcor-Viewer PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER org.alcorviewer.viewer
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})

option(ALCOR_BUILD_EXTENSIONS "Build sample extensions (disabled in the viewer by default)" ON)
if(ALCOR_BUILD_EXTENSIONS)
    add_subdirectory(extensions/screenshot)
    set(builtin_plugins Screenshot)
    if(APPLE)
        set(extension_dir "${CMAKE_CURRENT_BINARY_DIR}/Alcor-Viewer.app/Contents/MacOS/extensions")
    else()
        set(extension_dir "${CMAKE_CURRENT_BINARY_DIR}/extensions")
    endif()
    set_target_properties(${builtin_plugins} PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${extension_dir}")
    add_dependencies(Alcor-Viewer ${builtin_plugins})
endif()
if(WIN32)
    set(ALCOR_IMAGEFORMATS_DIR "" CACHE PATH "Directory with compatible optional Qt image format plugins")
endif()
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

install(TARGETS Alcor-Viewer BUNDLE DESTINATION . COMPONENT Runtime
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT Runtime)
if(ALCOR_BUILD_EXTENSIONS AND NOT APPLE)
    install(TARGETS ${builtin_plugins} LIBRARY DESTINATION ${CMAKE_INSTALL_BINDIR}/extensions COMPONENT Runtime)
endif()
qt_generate_deploy_app_script(TARGET Alcor-Viewer OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR NO_TRANSLATIONS)
install(SCRIPT ${deploy_script} COMPONENT Runtime)
if(WIN32)
    get_target_property(qmake_path Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(qt_bin "${qmake_path}" DIRECTORY)
    install(FILES "${qt_bin}/../translations/qtbase_zh_CN.qm" DESTINATION translations COMPONENT Runtime OPTIONAL)
    if(ALCOR_IMAGEFORMATS_DIR)
        install(FILES "${ALCOR_IMAGEFORMATS_DIR}/qtiff.dll"
            DESTINATION plugins/imageformats COMPONENT Runtime OPTIONAL)
    endif()
endif()
install(FILES LICENSE DESTINATION share/Alcor-Viewer COMPONENT Runtime)
install(FILES docs/THIRD_PARTY.md DESTINATION share/Alcor-Viewer COMPONENT Runtime OPTIONAL)
install(DIRECTORY extensions/screenshot DESTINATION examples COMPONENT SDK
    FILES_MATCHING PATTERN "*.cpp" PATTERN "*.json" PATTERN "CMakeLists.txt")
