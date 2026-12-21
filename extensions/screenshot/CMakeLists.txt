cmake_minimum_required(VERSION 3.25)
project(Screenshot VERSION 0.1.0 LANGUAGES CXX)
if(NOT TARGET Alcor::SDK)
    find_package(AlcorViewerSDK 0.1 CONFIG REQUIRED)
    find_package(Qt6 6.8 REQUIRED COMPONENTS LinguistTools)
endif()
alcor_add_plugin(Screenshot screenshot.cpp plugin.json)
qt_add_translations(
    TARGETS Screenshot
    SOURCE_TARGETS Screenshot
    TS_FILES i18n/screenshot_zh_CN.ts
    RESOURCE_PREFIX "/org.alcorviewer.screenshot/i18n"
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)
install(TARGETS Screenshot LIBRARY DESTINATION extensions COMPONENT Example EXCLUDE_FROM_ALL)
