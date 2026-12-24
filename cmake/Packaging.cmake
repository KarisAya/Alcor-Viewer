install(TARGETS Alcor-Viewer
    BUNDLE DESTINATION . COMPONENT Runtime
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Runtime
)

# A macOS bundle already contains its extensions beside the executable.
get_target_property(extensions Alcor-Viewer ALCOR_EXTENSIONS)
if(extensions AND APPLE)
    foreach(extension IN LISTS extensions)
        alcor_install_plugin(${extension}
            "${PROJECT_NAME}.app/Contents/MacOS/extensions" COMPONENT Runtime)
    endforeach()
elseif(extensions)
    foreach(extension IN LISTS extensions)
        alcor_install_plugin(${extension} "${CMAKE_INSTALL_BINDIR}/extensions" COMPONENT Runtime)
    endforeach()
endif()

qt_generate_deploy_app_script(
    TARGET Alcor-Viewer
    OUTPUT_SCRIPT deploy_viewer
    NO_TRANSLATIONS
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT "${deploy_viewer}" COMPONENT Runtime)

if(WIN32)
    set(ALCOR_IMAGEFORMATS_DIR "" CACHE PATH "Optional Qt image format plugins from a compatible kit")
    if(ALCOR_IMAGEFORMATS_DIR)
        install(FILES "${ALCOR_IMAGEFORMATS_DIR}/qtiff.dll"
            DESTINATION "${QT6_INSTALL_PLUGINS}/imageformats" COMPONENT Runtime OPTIONAL)
    endif()
endif()

install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}" COMPONENT Runtime)
install(FILES docs/THIRD_PARTY.md DESTINATION "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}" COMPONENT Runtime OPTIONAL)
install(DIRECTORY extensions/videoframe DESTINATION examples COMPONENT SDK
    FILES_MATCHING PATTERN "*.cpp" PATTERN "*.json" PATTERN "*.ts" PATTERN "CMakeLists.txt")
install(DIRECTORY extensions/imagesize DESTINATION examples COMPONENT SDK
    FILES_MATCHING PATTERN "*.cpp" PATTERN "*.json" PATTERN "*.txt")

set(CPACK_INSTALL_CMAKE_PROJECTS "${PROJECT_BINARY_DIR};${PROJECT_NAME};Runtime;/")
set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/packages")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_PACKAGE_VENDOR "AlcorViewer")
set(CPACK_PACKAGE_FILE_NAME "${PROJECT_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
if(WIN32)
    set(CPACK_GENERATOR ZIP)
elseif(APPLE)
    set(CPACK_GENERATOR DragNDrop)
else()
    set(CPACK_GENERATOR TGZ)
endif()
include(CPack)
