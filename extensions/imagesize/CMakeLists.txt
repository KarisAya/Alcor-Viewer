cmake_minimum_required(VERSION 3.25)
project(ImageSize VERSION 0.1.0 LANGUAGES CXX)
if(NOT TARGET Alcor::SDK)
    find_package(AlcorViewerSDK 0.1 CONFIG REQUIRED)
endif()

alcor_add_plugin(ImageSize imagesize.cpp plugin.json)
alcor_package_plugin(ImageSize RESOURCES size.txt formats/)
