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

set(ocr_runtime "${ppocr_ncnn_SOURCE_DIR}/${ALCOR_OCR_LIBRARY}")
alcor_add_plugin(ocr ocr.cpp plugin.json recognizer.h recognizer.cpp textlayout.h textlayout.cpp)
target_include_directories(ocr PRIVATE "${ppocr_ncnn_SOURCE_DIR}")
target_compile_definitions(ocr PRIVATE ALCOR_OCR_LIBRARY="${ALCOR_OCR_LIBRARY}")
target_link_libraries(ocr PRIVATE Qt6::Widgets)
target_compile_options(ocr PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>")
alcor_package_plugin(ocr RESOURCES models/)

add_custom_target(ocr_runtime
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ocr>/libs"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ocr_runtime}" "$<TARGET_FILE_DIR:ocr>/libs/"
    VERBATIM)
add_dependencies(ocr ocr_runtime)
install(FILES "${ocr_runtime}" DESTINATION "${ALCOR_EXTENSIONS_DIR}/ocr/libs" COMPONENT Runtime)
install(FILES "${ppocr_ncnn_SOURCE_DIR}/LICENSE" DESTINATION "${ALCOR_LICENSES_DIR}/ocr" COMPONENT Runtime)
install(DIRECTORY "${ppocr_ncnn_SOURCE_DIR}/licenses/" DESTINATION "${ALCOR_LICENSES_DIR}/ocr" COMPONENT Runtime)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${ALCOR_LICENSES_DIR}/ocr"
    RENAME ppocr-models-apache-2.0.txt COMPONENT Runtime)

qt_add_translations(
    TARGETS ocr
    SOURCE_TARGETS ocr
    TS_FILES
        i18n/ocr_zh_CN.ts
        i18n/ocr_zh_TW.ts
        i18n/ocr_ja.ts
    RESOURCE_PREFIX "/org.alcorviewer.ocr/i18n"
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)
