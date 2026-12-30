configure_file(check_notices.cmake.in check_notices.cmake @ONLY)
add_test(NAME runtime_notices
    COMMAND "${CMAKE_COMMAND}" "-DCONFIG=$<CONFIG>" -P "${CMAKE_CURRENT_BINARY_DIR}/check_notices.cmake")
