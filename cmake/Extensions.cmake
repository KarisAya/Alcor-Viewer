function(alcor_attach_extensions host)
    # QCoreApplication::applicationDirPath() includes the configuration and bundle layout.
    set_target_properties(${ARGN} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:${host}>/extensions"
    )
    add_dependencies(${host} ${ARGN})
    set_property(TARGET ${host} APPEND PROPERTY ALCOR_EXTENSIONS ${ARGN})
endfunction()
