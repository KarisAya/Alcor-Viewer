set(ffmpeg_tool_dir "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/ffmpeg")
set(ffmpeg_tools)
foreach(tool IN ITEMS ffmpeg ffprobe)
    set(program "${ffmpeg_tool_dir}/${tool}${CMAKE_EXECUTABLE_SUFFIX}")
    if(NOT EXISTS "${program}")
        message(FATAL_ERROR "FFmpeg Toolkit requires ${program}. Install vcpkg with the ff-toolkit manifest feature.")
    endif()
    list(APPEND ffmpeg_tools "${program}")
endforeach()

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
add_custom_target(ff_toolkit_tools
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ff_toolkit>/tools"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${ffmpeg_tools} "$<TARGET_FILE_DIR:ff_toolkit>/tools/"
    DEPENDS ${ffmpeg_tools}
    VERBATIM)
add_dependencies(ff_toolkit ff_toolkit_tools)

install(PROGRAMS ${ffmpeg_tools}
    DESTINATION "${ALCOR_EXTENSIONS_DIR}/ff_toolkit/tools" COMPONENT Runtime)
