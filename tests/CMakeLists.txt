if(APPLE AND ALCOR_BUILD_EXAMPLE)
    # Tests share one extensions directory outside the application bundle.
    add_custom_target(test_extensions
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:integration>/extensions"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:ImageDimensions>" "$<TARGET_FILE:Screenshot>"
            "$<TARGET_FILE_DIR:integration>/extensions/"
        DEPENDS ${example_plugins}
        VERBATIM)
endif()

function(viewer_test target)
    add_executable(${target} ${target}.cpp)
    target_link_libraries(${target} PRIVATE viewer Qt6::Test)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
    if(ALCOR_BUILD_EXAMPLE)
        add_dependencies(${target} ${example_plugins})
        target_compile_definitions(${target} PRIVATE EXAMPLE_PLUGIN="$<TARGET_FILE:ImageDimensions>"
            SCREENSHOT_PLUGIN="$<TARGET_FILE:Screenshot>")
        if(APPLE)
            add_dependencies(${target} test_extensions)
        endif()
    endif()
    add_test(NAME ${target} COMMAND ${target} -o -,txt -o ${target}.log,txt)
    set_tests_properties(${target} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    if(WIN32)
        set_property(TEST ${target} APPEND PROPERTY ENVIRONMENT "QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts")
        if(ALCOR_IMAGEFORMATS_DIR)
            set_property(TEST ${target} APPEND PROPERTY ENVIRONMENT "QT_PLUGIN_PATH=${ALCOR_IMAGEFORMATS_DIR}/..")
        endif()
    endif()
endfunction()
viewer_test(viewer_tests)
viewer_test(integration)
if(WIN32)
    viewer_test(window_frame)
    set_tests_properties(window_frame PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=windows" SKIP_RETURN_CODE 77)
endif()
set(ALCOR_TEST_MEDIA "" CACHE PATH "Optional directory containing the FFmpeg test fixtures")
if(ALCOR_TEST_MEDIA)
    viewer_test(video_tests)
    set_property(TEST video_tests APPEND PROPERTY ENVIRONMENT "ALCOR_TEST_MEDIA=${ALCOR_TEST_MEDIA}")
endif()
# Slow performance measurements are opt-in and never gate normal builds.
add_executable(viewer_bench EXCLUDE_FROM_ALL benchmarks.cpp)
target_link_libraries(viewer_bench PRIVATE viewer Qt6::Test)
if(WIN32)
    target_link_libraries(viewer_bench PRIVATE psapi)
endif()
