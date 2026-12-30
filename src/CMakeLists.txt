qt_add_library(viewer STATIC
    app/startup.cpp app/startup.h

    canvas/viewport.cpp canvas/viewport.h
    canvas/canvas.cpp canvas/canvas.h

    files/directoryindex.cpp files/directoryindex.h
    files/files.cpp files/files.h
    files/mediafiles.cpp files/mediafiles.h

    media/imagereader.cpp media/imagereader.h
    media/imagequeue.cpp media/imagequeue.h
    media/framereader.cpp media/framereader.h
    media/animation.cpp media/animation.h
    media/videoplayer.cpp media/videoplayer.h
    media/mediasession.cpp media/mediasession.h

    plugins/manifest.cpp plugins/manifest.h
    plugins/registration.cpp plugins/registration.h
    plugins/pluginmanager.cpp plugins/pluginmanager.h
    plugins/ui/pluginform.cpp plugins/ui/pluginform.h
    plugins/ui/pluginsettings.cpp plugins/ui/pluginsettings.h

    printing/imageprintjob.cpp printing/imageprintjob.h
    printing/imageprintdialog.cpp printing/imageprintdialog.h

    ui/controls.cpp ui/controls.h
    ui/dialog.cpp ui/dialog.h
    ui/window/mainwindow.cpp ui/window/mainwindow.h ui/window/mainwindow.ui
    ui/window/videocontrols.cpp ui/window/videocontrols.h
    ui/window/viewbar.cpp ui/window/viewbar.h
)
string(JOIN "\", \"" image_suffixes ${alcor_image_extensions})
string(JOIN "\", \"" video_suffixes ${alcor_video_extensions})
configure_file(files/mediaformats.h.in mediaformats.h @ONLY)
target_include_directories(viewer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
set_property(TARGET viewer PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/ui/window")
target_compile_features(viewer PUBLIC cxx_std_20)
target_link_libraries(viewer
    PUBLIC Alcor::SDK Qt6::Widgets Qt6::Concurrent Qt6::Multimedia Qt6::PrintSupport
    PRIVATE WebP::webpdemux WebP::webp avif
)
target_compile_options(viewer PRIVATE
    "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>"
)
if(WIN32)
    target_sources(viewer PRIVATE ui/window/mainwindow_win.cpp)
    target_link_libraries(viewer PRIVATE shell32)
else()
    # Keep the Windows caption buttons in the catalog on every development platform.
    set(extra_translation_sources ui/window/mainwindow_win.cpp)
endif()

qt_add_executable(Alcor-Viewer WIN32 MACOSX_BUNDLE app/main.cpp)
target_link_libraries(Alcor-Viewer PRIVATE viewer)
qt_add_resources(Alcor-Viewer app_icons PREFIX "/icons" BASE "app"
    FILES app/app.svg app/app-48.png app/app-256.png)
if(WIN32)
    set(icon_rc "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    file(CONFIGURE OUTPUT "${icon_rc}" CONTENT "1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/app/app.ico\"\n")
    set_source_files_properties("${icon_rc}" PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/app/app.ico")
    target_sources(Alcor-Viewer PRIVATE "${icon_rc}")
elseif(APPLE)
    set_source_files_properties(app/app.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(Alcor-Viewer PRIVATE app/app.icns)
    set_target_properties(Alcor-Viewer PROPERTIES
        MACOSX_BUNDLE_ICON_FILE app.icns
        MACOSX_BUNDLE_GUI_IDENTIFIER "${ALCOR_APP_ID}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
elseif(LINUX)
    target_compile_definitions(Alcor-Viewer PRIVATE ALCOR_APP_ID="${ALCOR_APP_ID}")
endif()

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
