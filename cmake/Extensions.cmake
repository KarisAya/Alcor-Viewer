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
    set_property(TARGET ${host} APPEND PROPERTY ALCOR_EXTENSIONS ${ARGN})
endfunction()
