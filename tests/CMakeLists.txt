find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

alcor_add_plugin(ModeProbe modeprobe.cpp modeprobe.json)
alcor_add_plugin(StillProbe stillprobe.cpp stillprobe.json)
qt_add_executable(media_tests media_tests.cpp)
set_target_properties(media_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(media_tests PRIVATE viewer Qt6::Test)
alcor_attach_extensions(media_tests ModeProbe StillProbe)

set(ALCOR_FIXTURES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" CACHE PATH "Directory with the optional media test files")
target_compile_definitions(media_tests PRIVATE
    ALCOR_FIXTURES="${ALCOR_FIXTURES}"
    ALCOR_LOCAL_MEDIA="${CMAKE_CURRENT_SOURCE_DIR}/media"
)
add_test(NAME media COMMAND media_tests -o -,txt -o media.log,txt)
set_tests_properties(media PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 75)

qt_add_executable(i18n_tests i18n_tests.cpp)
set_target_properties(i18n_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(i18n_tests PRIVATE viewer Qt6::Test)
if(TARGET Videoframe)
    add_dependencies(i18n_tests Videoframe)
    target_compile_definitions(i18n_tests PRIVATE ALCOR_VIDEOFRAME_DIR="$<TARGET_FILE_DIR:Videoframe>")
endif()
add_test(NAME i18n COMMAND i18n_tests -o -,txt -o i18n.log,txt)
set_tests_properties(i18n PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)

if(TARGET Qt6::lcheck)
    foreach(language IN LISTS QT_I18N_TRANSLATED_LANGUAGES)
        add_test(NAME i18n_viewer_${language} COMMAND Qt6::lcheck --check-finished
            "${PROJECT_SOURCE_DIR}/src/i18n/alcor_${language}.ts")
        if(TARGET Videoframe)
            add_test(NAME i18n_videoframe_${language} COMMAND Qt6::lcheck --check-finished
                "${PROJECT_SOURCE_DIR}/extensions/videoframe/i18n/videoframe_${language}.ts")
        endif()
    endforeach()
endif()
