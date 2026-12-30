function(alcor_attach_extensions host)
    # QCoreApplication::applicationDirPath() includes the configuration and bundle layout.
    foreach(plugin IN LISTS ARGN)
        get_property(subdir TARGET ${plugin} PROPERTY ALCOR_PLUGIN_SUBDIR)
        set(output "$<TARGET_FILE_DIR:${host}>/extensions${subdir}")
        set_target_properties(${plugin} PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${output}"
            RUNTIME_OUTPUT_DIRECTORY "${output}")
    endforeach()
    add_dependencies(${host} ${ARGN})
endfunction()

if(APPLE)
    set(ALCOR_EXTENSIONS_DIR "${PROJECT_NAME}.app/Contents/MacOS/extensions")
    set(ALCOR_NOTICES_DIR "${PROJECT_NAME}.app/Contents/Resources")
else()
    set(ALCOR_EXTENSIONS_DIR "${CMAKE_INSTALL_BINDIR}/extensions")
    set(ALCOR_NOTICES_DIR "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}")
endif()

set(ALCOR_LICENSES_DIR "${ALCOR_NOTICES_DIR}/licenses")

if(WIN32)
    set(CPACK_GENERATOR ZIP)
    set(ALCOR_PLATFORM windows-x86_64)
elseif(APPLE)
    set(CPACK_GENERATOR DragNDrop)
    set(ALCOR_PLATFORM macos-${CMAKE_SYSTEM_PROCESSOR})
else()
    set(CPACK_GENERATOR TGZ)
    string(REPLACE aarch64 arm64 arch "${CMAKE_SYSTEM_PROCESSOR}")
    set(ALCOR_PLATFORM linux-${arch})
endif()

set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${ALCOR_PLATFORM}")
set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/packages")
set(ALCOR_SOURCE_ARCHIVE "${CPACK_PACKAGE_FILE_NAME}-sources.zip")

install(TARGETS Alcor-Viewer BUNDLE DESTINATION . COMPONENT Runtime
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Runtime)

if(LINUX)
    configure_file(src/app/app.desktop.in "${ALCOR_APP_ID}.desktop" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${ALCOR_APP_ID}.desktop"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" COMPONENT Runtime)
    set(icon_theme "${CMAKE_INSTALL_DATADIR}/icons/hicolor")
    install(FILES src/app/app.svg DESTINATION "${icon_theme}/scalable/apps"
        RENAME "${ALCOR_APP_ID}.svg" COMPONENT Runtime)
    foreach(size IN ITEMS 48 256)
        install(FILES "src/app/app-${size}.png" DESTINATION "${icon_theme}/${size}x${size}/apps"
            RENAME "${ALCOR_APP_ID}.png" COMPONENT Runtime)
    endforeach()
endif()

if(ALCOR_BUILD_EXTENSIONS)
    add_subdirectory(extensions/videoframe)
    if(WIN32)
        set(ALCOR_PPOCR_LIBRARY ppocr_ncnn.dll)
    elseif(APPLE)
        set(ALCOR_PPOCR_LIBRARY libppocr_ncnn.dylib)
    else()
        set(ALCOR_PPOCR_LIBRARY libppocr_ncnn.so)
    endif()
    add_subdirectory(extensions/ppocr)
    add_subdirectory(extensions/ff_toolkit)
    set(plugins Videoframe ppocr ff_toolkit)
    alcor_attach_extensions(Alcor-Viewer ${plugins})
    foreach(plugin IN LISTS plugins)
        alcor_install_plugin(${plugin} "${ALCOR_EXTENSIONS_DIR}" COMPONENT Runtime)
    endforeach()
endif()

# Install inside the bundle before macdeployqt signs it.
configure_file(cmake/SOURCES.txt.in SOURCES.txt @ONLY)
install(FILES LICENSE docs/THIRD_PARTY.md "${PROJECT_BINARY_DIR}/SOURCES.txt"
    DESTINATION "${ALCOR_NOTICES_DIR}" COMPONENT Runtime)
install(DIRECTORY docs/licenses/ DESTINATION "${ALCOR_LICENSES_DIR}" COMPONENT Runtime
    PATTERN "windows" EXCLUDE PATTERN "linux" EXCLUDE)
if(MINGW)
    install(DIRECTORY docs/licenses/windows DESTINATION "${ALCOR_LICENSES_DIR}" COMPONENT Runtime)
elseif(LINUX)
    install(DIRECTORY docs/licenses/linux DESTINATION "${ALCOR_LICENSES_DIR}" COMPONENT Runtime)
endif()
foreach(port IN ITEMS libwebp libavif aom libyuv libjpeg-turbo)
    install(FILES "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${port}/copyright"
        DESTINATION "${ALCOR_LICENSES_DIR}" RENAME "${port}.txt" COMPONENT Runtime)
endforeach()
qt_generate_deploy_app_script(TARGET Alcor-Viewer OUTPUT_SCRIPT deploy_viewer NO_TRANSLATIONS)
install(SCRIPT "${deploy_viewer}" COMPONENT Runtime)

# Keep ordinary builds and installs independent of the source download cache.
find_package(Python3 3.10 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    get_filename_component(qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
    add_custom_target(third_party_sources
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/cmake/package_sources.py"
            --output "${CPACK_PACKAGE_DIRECTORY}/sources/${ALCOR_SOURCE_ARCHIVE}"
            --qt-prefix "${qt_prefix}" --qt-version "${Qt6_VERSION}"
            --platform "${ALCOR_PLATFORM}" --compiler "${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
            --triplet "${VCPKG_TARGET_TRIPLET}" --extensions "$<IF:$<BOOL:${ALCOR_BUILD_EXTENSIONS}>,ON,OFF>"
            --build-dir "${PROJECT_BINARY_DIR}"
        VERBATIM USES_TERMINAL)
endif()

install(DIRECTORY extensions/videoframe DESTINATION examples COMPONENT SDK
    FILES_MATCHING PATTERN "*.cpp" PATTERN "*.json" PATTERN "*.ts" PATTERN "*.txt")

set(CPACK_INSTALL_CMAKE_PROJECTS "${PROJECT_BINARY_DIR};${PROJECT_NAME};Runtime;/")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_PACKAGE_VENDOR AlcorViewer)
include(CPack)
