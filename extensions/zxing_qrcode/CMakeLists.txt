set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS vcpkg.json)
set(install_root "${CMAKE_CURRENT_BINARY_DIR}/vcpkg_installed")
if(VCPKG_HOST_TRIPLET)
    set(host_triplet "--host-triplet=${VCPKG_HOST_TRIPLET}")
endif()
execute_process(
    COMMAND "$ENV{VCPKG_ROOT}/vcpkg${CMAKE_EXECUTABLE_SUFFIX}" install
        "--triplet=${VCPKG_TARGET_TRIPLET}" ${host_triplet}
        "--x-manifest-root=${CMAKE_CURRENT_SOURCE_DIR}"
        "--x-install-root=${install_root}"
    COMMAND_ERROR_IS_FATAL ANY)

set(prefix "${install_root}/${VCPKG_TARGET_TRIPLET}")
find_package(ZXing CONFIG REQUIRED PATHS "${prefix}" NO_DEFAULT_PATH)

alcor_add_plugin(zxing_qrcode zxing_qrcode.cpp plugin.json)
target_link_libraries(zxing_qrcode PRIVATE ZXing::ZXing Qt6::Concurrent)
target_compile_options(zxing_qrcode PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>")
alcor_package_plugin(zxing_qrcode)
install(FILES "${prefix}/share/nu-book-zxing-cpp/copyright"
    DESTINATION "${ALCOR_LICENSES_DIR}/zxing_qrcode" RENAME "nu-book-zxing-cpp.txt" COMPONENT Runtime)

qt_add_translations(
    TARGETS zxing_qrcode
    SOURCE_TARGETS zxing_qrcode
    TS_FILES
        i18n/zxing_qrcode_zh_CN.ts
        i18n/zxing_qrcode_zh_TW.ts
        i18n/zxing_qrcode_ja.ts
    RESOURCE_PREFIX "/org.alcorviewer.zxing_qrcode/i18n"
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)
