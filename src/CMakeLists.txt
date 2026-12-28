qt_add_library(viewer STATIC
    app/startup.cpp app/startup.h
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
    plugins/registration.cpp plugins/registration.h
    plugins/pluginmanager.cpp plugins/pluginmanager.h
    ui/videocontrols.cpp ui/videocontrols.h
    ui/viewbar.cpp ui/viewbar.h
    ui/controls.cpp ui/controls.h
    ui/dialog.cpp ui/dialog.h
    ui/pluginform.cpp ui/pluginform.h
    ui/pluginsettings.cpp ui/pluginsettings.h
    ui/imageprintjob.cpp ui/imageprintjob.h
    ui/imageprintdialog.cpp ui/imageprintdialog.h
    ui/mainwindow.cpp ui/mainwindow.h ui/mainwindow.ui
)
target_include_directories(viewer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
set_property(TARGET viewer PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/ui")
target_compile_features(viewer PUBLIC cxx_std_20)
target_link_libraries(viewer
    PUBLIC Alcor::SDK Qt6::Widgets Qt6::Concurrent Qt6::Multimedia Qt6::PrintSupport
    PRIVATE WebP::webpdemux WebP::webp avif
)
target_compile_options(viewer PRIVATE
    "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>"
)
if(WIN32)
    target_sources(viewer PRIVATE platform/window_win.cpp)
    target_link_libraries(viewer PRIVATE shell32)
else()
    # Keep the Windows caption buttons in the catalog on every development platform.
    set(extra_translation_sources platform/window_win.cpp)
endif()

qt_add_executable(Alcor-Viewer WIN32 MACOSX_BUNDLE app/main.cpp)
target_link_libraries(Alcor-Viewer PRIVATE viewer)
set_target_properties(Alcor-Viewer PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER org.alcorviewer.viewer
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

qt_add_translations(
    TARGETS viewer
    SOURCE_TARGETS viewer Alcor-Viewer
    SOURCES ${extra_translation_sources}
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}"
    TS_FILE_BASE alcor
    TS_FILE_DIR i18n
    NO_GENERATE_PLURALS_TS_FILE
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)

# Qt 6.8 predates MERGE_QT_TRANSLATIONS. Embed the available Qt catalogs alongside our own.
cmake_path(ABSOLUTE_PATH QT6_INSTALL_TRANSLATIONS BASE_DIRECTORY "${QT6_INSTALL_PREFIX}"
    NORMALIZE OUTPUT_VARIABLE qt_translations_dir)
foreach(language IN LISTS QT_I18N_TRANSLATED_LANGUAGES)
    list(APPEND qt_catalogs "${qt_translations_dir}/qtbase_${language}.qm"
                            "${qt_translations_dir}/qtmultimedia_${language}.qm")
endforeach()
qt_add_resources(viewer qt_translations PREFIX "/i18n" BASE "${qt_translations_dir}" FILES ${qt_catalogs})
