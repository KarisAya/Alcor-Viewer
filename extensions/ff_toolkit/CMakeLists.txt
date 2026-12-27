if(NOT DEFINED ENV{VCPKG_ROOT})
    message(FATAL_ERROR "FFmpeg Toolkit requires VCPKG_ROOT to point to the vcpkg checkout.")
endif()
file(TO_CMAKE_PATH "$ENV{VCPKG_ROOT}" ff_toolkit_vcpkg_root)
if(CMAKE_HOST_WIN32)
    set(ff_toolkit_vcpkg_executable "${ff_toolkit_vcpkg_root}/vcpkg.exe")
else()
    set(ff_toolkit_vcpkg_executable "${ff_toolkit_vcpkg_root}/vcpkg")
endif()
if(NOT EXISTS "${ff_toolkit_vcpkg_executable}")
    message(FATAL_ERROR "FFmpeg Toolkit requires ${ff_toolkit_vcpkg_executable}.")
endif()

set(ff_toolkit_vcpkg_installed_dir "${CMAKE_CURRENT_BINARY_DIR}/vcpkg_installed")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg.json")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-configuration.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/vcpkg-configuration.json")
endif()

set(ff_toolkit_vcpkg_args
    install
    --triplet "${VCPKG_TARGET_TRIPLET}"
    --vcpkg-root "${ff_toolkit_vcpkg_root}"
    --x-wait-for-lock
    "--x-manifest-root=${CMAKE_CURRENT_SOURCE_DIR}"
    "--x-install-root=${ff_toolkit_vcpkg_installed_dir}")
if(DEFINED VCPKG_HOST_TRIPLET AND NOT VCPKG_HOST_TRIPLET STREQUAL "")
    list(APPEND ff_toolkit_vcpkg_args "--host-triplet=${VCPKG_HOST_TRIPLET}")
endif()
foreach(overlay_port IN LISTS VCPKG_OVERLAY_PORTS)
    list(APPEND ff_toolkit_vcpkg_args "--overlay-ports=${overlay_port}")
endforeach()
foreach(overlay_triplet IN LISTS VCPKG_OVERLAY_TRIPLETS)
    list(APPEND ff_toolkit_vcpkg_args "--overlay-triplets=${overlay_triplet}")
endforeach()
if(DEFINED VCPKG_FEATURE_FLAGS OR DEFINED CACHE{VCPKG_FEATURE_FLAGS})
    list(JOIN VCPKG_FEATURE_FLAGS "," ff_toolkit_vcpkg_feature_flags)
    list(APPEND ff_toolkit_vcpkg_args "--feature-flags=${ff_toolkit_vcpkg_feature_flags}")
endif()
if(VCPKG_MANIFEST_NO_DEFAULT_FEATURES)
    list(APPEND ff_toolkit_vcpkg_args --x-no-default-features)
endif()
if(VCPKG_INSTALL_OPTIONS)
    list(APPEND ff_toolkit_vcpkg_args ${VCPKG_INSTALL_OPTIONS})
endif()

execute_process(
    COMMAND "${ff_toolkit_vcpkg_executable}" ${ff_toolkit_vcpkg_args}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    RESULT_VARIABLE ff_toolkit_vcpkg_result
    OUTPUT_VARIABLE ff_toolkit_vcpkg_output
    ERROR_VARIABLE ff_toolkit_vcpkg_error
    ECHO_OUTPUT_VARIABLE
    ECHO_ERROR_VARIABLE)
if(NOT ff_toolkit_vcpkg_result STREQUAL "0")
    message(FATAL_ERROR
        "FFmpeg Toolkit's vcpkg install failed.\n"
        "${ff_toolkit_vcpkg_output}\n${ff_toolkit_vcpkg_error}")
endif()

set(ffmpeg_tool_dir
    "${ff_toolkit_vcpkg_installed_dir}/${VCPKG_TARGET_TRIPLET}/tools/ffmpeg")
set(ffmpeg_tools)
foreach(tool IN ITEMS ffmpeg ffprobe)
    set(program "${ffmpeg_tool_dir}/${tool}${CMAKE_EXECUTABLE_SUFFIX}")
    if(NOT EXISTS "${program}")
        message(FATAL_ERROR "FFmpeg Toolkit requires ${program}, but vcpkg did not install it.")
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

foreach(port IN ITEMS ffmpeg mp3lame openh264 opus aom)
    install(FILES
        "${ff_toolkit_vcpkg_installed_dir}/${VCPKG_TARGET_TRIPLET}/share/${port}/copyright"
        DESTINATION "${ALCOR_LICENSES_DIR}/ff_toolkit"
        RENAME "${port}.txt"
        COMPONENT Runtime)
endforeach()
