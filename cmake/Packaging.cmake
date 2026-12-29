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
else()
    set(ALCOR_EXTENSIONS_DIR "${CMAKE_INSTALL_BINDIR}/extensions")
endif()

set(ALCOR_LICENSES_DIR "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/licenses")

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

qt_generate_deploy_app_script(TARGET Alcor-Viewer OUTPUT_SCRIPT deploy_viewer NO_TRANSLATIONS)
install(SCRIPT "${deploy_viewer}" COMPONENT Runtime)
install(FILES LICENSE docs/THIRD_PARTY.md DESTINATION "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}" COMPONENT Runtime)
foreach(port IN ITEMS libwebp libavif aom libyuv libjpeg-turbo)
    install(FILES "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${port}/copyright"
        DESTINATION "${ALCOR_LICENSES_DIR}" RENAME "${port}.txt" COMPONENT Runtime)
endforeach()
install(DIRECTORY extensions/videoframe DESTINATION examples COMPONENT SDK
    FILES_MATCHING PATTERN "*.cpp" PATTERN "*.json" PATTERN "*.ts" PATTERN "*.txt")

set(CPACK_INSTALL_CMAKE_PROJECTS "${PROJECT_BINARY_DIR};${PROJECT_NAME};Runtime;/")
set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/packages")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_PACKAGE_VENDOR AlcorViewer)
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${ALCOR_PLATFORM}")
include(CPack)
