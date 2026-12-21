cmake_minimum_required(VERSION 3.25)
project(Videoframe VERSION 0.1.0 LANGUAGES CXX)
if(NOT TARGET Alcor::SDK)
    find_package(AlcorViewerSDK 0.1 CONFIG REQUIRED)
    find_package(Qt6 6.8 REQUIRED COMPONENTS LinguistTools)
endif()
alcor_add_plugin(Videoframe videoframe.cpp plugin.json)
qt_add_translations(
    TARGETS Videoframe
    SOURCE_TARGETS Videoframe
    TS_FILES
        i18n/videoframe_zh_CN.ts
        i18n/videoframe_zh_TW.ts
        i18n/videoframe_ja.ts
    RESOURCE_PREFIX "/org.alcorviewer.videoframe/i18n"
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)
install(TARGETS Videoframe LIBRARY DESTINATION extensions COMPONENT Example EXCLUDE_FROM_ALL)
