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
