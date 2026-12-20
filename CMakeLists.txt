cmake_minimum_required(VERSION 3.19)
project(Alcor-Viewer LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

qt_add_executable(Alcor-Viewer
    WIN32 MACOSX_BUNDLE
    src/app/main.cpp
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.ui
)

target_include_directories(Alcor-Viewer
    PRIVATE src/ui
)

target_link_libraries(Alcor-Viewer
    PRIVATE
        Qt::Core
        Qt::Widgets
)

install(TARGETS Alcor-Viewer
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET Alcor-Viewer
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
