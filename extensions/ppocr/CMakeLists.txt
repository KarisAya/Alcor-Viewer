include(FetchContent)
set(version v0.2.0)
set(sha256_windows-x86_64 72068d453d271ffd8e0dcb6045a4a13ea05ca9bc0620b79cd7bb3b10ebadae53)
set(sha256_linux-x86_64 ce334bc937b4447b6fbe24804aaa5e92c220ed8ff10c163449651e62d0ca7b8b)
set(sha256_linux-arm64 d71e86f2478d84b05356d6aa675da024466ec585a52afc0d9bcd5dc44e22ade3)
set(sha256_macos-arm64 01d2fc51e108b500eb1302be323d31d50303a190674bbf2ac167b975f0e14616)
FetchContent_Declare(ppocr_ncnn
    URL "https://github.com/KarisAya/PaddleOCR-ncnn-CPP/releases/download/${version}/paddleocr-ncnn-${version}-${ALCOR_PLATFORM}.zip"
    URL_HASH "SHA256=${sha256_${ALCOR_PLATFORM}}")
FetchContent_MakeAvailable(ppocr_ncnn)

if(WIN32)
    set(ppocr_library ppocr_ncnn.dll)
else()
    set(ppocr_library "libppocr_ncnn${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()
set(ppocr_runtime "${ppocr_ncnn_SOURCE_DIR}/${ppocr_library}")
alcor_add_plugin(ppocr ppocr.cpp plugin.json recognizer.h recognizer.cpp textlayout.h textlayout.cpp)
target_include_directories(ppocr PRIVATE "${ppocr_ncnn_SOURCE_DIR}")
target_compile_definitions(ppocr PRIVATE ALCOR_PPOCR_LIBRARY="${ppocr_library}")
target_compile_options(ppocr PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>")
alcor_package_plugin(ppocr RESOURCES models/)

add_custom_target(ppocr_runtime
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ppocr>/libs"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ppocr_runtime}" "$<TARGET_FILE_DIR:ppocr>/libs/"
    VERBATIM)
add_dependencies(ppocr ppocr_runtime)
install(FILES "${ppocr_runtime}" DESTINATION "${ALCOR_EXTENSIONS_DIR}/ppocr/libs" COMPONENT Runtime)
install(FILES "${ppocr_ncnn_SOURCE_DIR}/LICENSE" DESTINATION "${ALCOR_LICENSES_DIR}/ppocr" COMPONENT Runtime)
install(DIRECTORY "${ppocr_ncnn_SOURCE_DIR}/licenses/" DESTINATION "${ALCOR_LICENSES_DIR}/ppocr" COMPONENT Runtime)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${ALCOR_LICENSES_DIR}/ppocr"
    RENAME ppocr-models-apache-2.0.txt COMPONENT Runtime)

qt_add_translations(
    TARGETS ppocr
    SOURCE_TARGETS ppocr
    TS_FILES
        i18n/ppocr_zh_CN.ts
        i18n/ppocr_zh_TW.ts
        i18n/ppocr_ja.ts
    RESOURCE_PREFIX "/org.alcorviewer.ppocr/i18n"
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)
