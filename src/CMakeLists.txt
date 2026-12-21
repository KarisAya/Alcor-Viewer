qt_add_library(viewer STATIC
    core/directoryindex.cpp core/directoryindex.h
    media/imagereader.cpp media/imagereader.h
    media/imagequeue.cpp media/imagequeue.h
    media/framereader.cpp media/framereader.h
    media/animation.cpp media/animation.h
    media/videoplayer.cpp media/videoplayer.h
    media/mediasession.cpp media/mediasession.h
    canvas/viewport.cpp canvas/viewport.h
    canvas/canvas.cpp canvas/canvas.h
    platform/files.cpp platform/files.h
    plugins/manifest.cpp plugins/manifest.h
    plugins/pluginmanager.cpp plugins/pluginmanager.h
    ui/videocontrols.cpp ui/videocontrols.h
    ui/viewbar.cpp ui/viewbar.h
    ui/controls.cpp ui/controls.h
    ui/mainwindow.cpp ui/mainwindow.h ui/mainwindow.ui
)
target_include_directories(viewer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
set_property(TARGET viewer PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/ui")
target_compile_features(viewer PUBLIC cxx_std_20)
target_link_libraries(viewer
    PUBLIC Alcor::SDK Qt6::Widgets Qt6::Concurrent Qt6::Multimedia
    PRIVATE webpdemux avif
)
target_compile_options(viewer PRIVATE
    "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>"
)
if(WIN32)
    target_sources(viewer PRIVATE platform/window_win.cpp)
    target_link_libraries(viewer PRIVATE shell32)
endif()

qt_add_executable(Alcor-Viewer WIN32 MACOSX_BUNDLE app/main.cpp)
target_link_libraries(Alcor-Viewer PRIVATE viewer)
set_target_properties(Alcor-Viewer PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER org.alcorviewer.viewer
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)
