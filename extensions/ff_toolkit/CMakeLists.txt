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

alcor_add_plugin(ff_toolkit ff_toolkit.cpp plugin.json)
alcor_package_plugin(ff_toolkit)
target_compile_options(ff_toolkit PRIVATE "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>")
qt_add_translations(
    TARGETS ff_toolkit
    SOURCE_TARGETS ff_toolkit
    TS_FILES
        i18n/ff_toolkit_zh_CN.ts
        i18n/ff_toolkit_zh_TW.ts
        i18n/ff_toolkit_ja.ts
    RESOURCE_PREFIX "/org.alcorviewer.ff_toolkit/i18n"
    LUPDATE_OPTIONS -locations none -no-obsolete
    LRELEASE_OPTIONS -nounfinished
)

set(prefix "${install_root}/${VCPKG_TARGET_TRIPLET}")
set(ffmpeg_tools
    "${prefix}/tools/ffmpeg/ffmpeg${CMAKE_EXECUTABLE_SUFFIX}"
    "${prefix}/tools/ffmpeg/ffprobe${CMAKE_EXECUTABLE_SUFFIX}")
set(tools_dir "$<TARGET_FILE_DIR:ff_toolkit>/tools")
add_custom_target(ff_toolkit_tools
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${tools_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${ffmpeg_tools} "${tools_dir}"
    VERBATIM)
add_dependencies(ff_toolkit ff_toolkit_tools)

install(PROGRAMS ${ffmpeg_tools}
    DESTINATION "${ALCOR_EXTENSIONS_DIR}/ff_toolkit/tools" COMPONENT Runtime)
foreach(port IN ITEMS ffmpeg mp3lame openh264 opus aom x264 x265)
    install(FILES "${prefix}/share/${port}/copyright"
        DESTINATION "${ALCOR_LICENSES_DIR}/ff_toolkit"
        RENAME "${port}.txt" COMPONENT Runtime)
endforeach()
