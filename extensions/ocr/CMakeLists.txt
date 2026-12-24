# The release workflow builds the native package separately. Local builds
# can reuse an installed package without ncnn, OpenCV or vcpkg on the Qt path.
if(WIN32)
    set(ocr_os windows)
    set(ocr_library ppocr_ncnn.dll)
elseif(APPLE)
    set(ocr_os macos)
    set(ocr_library libppocr_ncnn.dylib)
else()
    set(ocr_os linux)
    set(ocr_library libppocr_ncnn.so)
endif()
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" ocr_arch)
if(ocr_arch MATCHES "^(amd64|x86_64)$")
    set(ocr_arch x86_64)
elseif(ocr_arch STREQUAL "aarch64")
    set(ocr_arch arm64)
endif()
set(ocr_package "paddleocr-ncnn-v0.2.0-${ocr_os}-${ocr_arch}")
set(ALCOR_OCR_DIR "${ALCOR_DOWNLOAD_DIR}/${ocr_package}" CACHE PATH
    "Installed PaddleOCR-ncnn-CPP v0.2.0 package (header, native library and licenses)")
foreach(file IN ITEMS ppocr_ncnn.h ${ocr_library} LICENSE licenses)
    if(NOT EXISTS "${ALCOR_OCR_DIR}/${file}")
        message(FATAL_ERROR "Missing ${ALCOR_OCR_DIR}/${file}. Install PaddleOCR-ncnn-CPP v0.2.0 "
            "or set -DALCOR_OCR_DIR=<extracted package>. See README.md.")
    endif()
endforeach()

alcor_add_plugin(ocr ocr.cpp plugin.json recognizer.h recognizer.cpp textlayout.h textlayout.cpp)
target_include_directories(ocr PRIVATE "${ALCOR_OCR_DIR}")
target_compile_definitions(ocr PRIVATE ALCOR_OCR_LIBRARY="${ocr_library}")
target_link_libraries(ocr PRIVATE Qt6::Widgets)
target_compile_options(ocr PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>")
alcor_package_plugin(ocr RESOURCES models/)
add_custom_target(ocr_runtime
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ocr>/libs"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ALCOR_OCR_DIR}/${ocr_library}" "$<TARGET_FILE_DIR:ocr>/libs/"
    VERBATIM)
add_dependencies(ocr ocr_runtime)
if(APPLE)
    set(ocr_install_libdir "${PROJECT_NAME}.app/Contents/MacOS/extensions/ocr/libs")
else()
    set(ocr_install_libdir "${CMAKE_INSTALL_BINDIR}/extensions/ocr/libs")
endif()
install(FILES "${ALCOR_OCR_DIR}/${ocr_library}" DESTINATION "${ocr_install_libdir}" COMPONENT Runtime)
set(licenses "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/licenses/ocr")
install(FILES "${ALCOR_OCR_DIR}/LICENSE" DESTINATION "${licenses}" COMPONENT Runtime)
install(DIRECTORY "${ALCOR_OCR_DIR}/licenses/" DESTINATION "${licenses}" COMPONENT Runtime)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${licenses}"
    RENAME "ppocr-models-apache-2.0.txt" COMPONENT Runtime)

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
