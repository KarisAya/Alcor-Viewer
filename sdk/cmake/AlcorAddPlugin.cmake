function(alcor_add_plugin target entry manifest)
    qt6_add_plugin(${target} SHARED "${entry}" "${manifest}" ${ARGN})
    set_target_properties(${target} PROPERTIES AUTOMOC ON PREFIX "")
    # The entry point includes the moc output that embeds the JSON metadata.
    cmake_path(ABSOLUTE_PATH manifest NORMALIZE)
    set_property(SOURCE "${entry}" APPEND PROPERTY OBJECT_DEPENDS "${manifest}")
    target_link_libraries(${target} PRIVATE Alcor::SDK)
endfunction()

# Install only the module and declared resources, never other build artifacts.
function(alcor_install_plugin target destination)
    get_property(subdir TARGET ${target} PROPERTY ALCOR_PLUGIN_SUBDIR)
    string(APPEND destination "${subdir}")
    install(TARGETS ${target}
        LIBRARY DESTINATION "${destination}" ${ARGN}
        RUNTIME DESTINATION "${destination}" ${ARGN})

    get_property(resources TARGET ${target} PROPERTY ALCOR_PLUGIN_RESOURCES)
    get_target_property(source_dir ${target} SOURCE_DIR)
    foreach(resource IN LISTS resources)
        cmake_path(GET resource PARENT_PATH parent)
        set(source "${source_dir}/${resource}")
        if(IS_DIRECTORY "${source}")
            install(DIRECTORY "${source}" DESTINATION "${destination}/${parent}" ${ARGN})
        else()
            install(FILES "${source}" DESTINATION "${destination}/${parent}" ${ARGN})
        endif()
    endforeach()
endfunction()

function(alcor_package_plugin target)
    cmake_parse_arguments(PARSE_ARGV 1 package "" "" "RESOURCES")
    if(package_UNPARSED_ARGUMENTS OR package_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Usage: alcor_package_plugin(target [RESOURCES file_or_directory ...])")
    endif()

    set(output "${CMAKE_CURRENT_BINARY_DIR}")
    get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(multi_config)
        string(APPEND output "/$<CONFIG>")
    endif()
    string(APPEND output "/extensions/${target}")
    set_target_properties(${target} PROPERTIES
        ALCOR_PLUGIN_SUBDIR "/${target}"
        LIBRARY_OUTPUT_DIRECTORY "${output}"
        RUNTIME_OUTPUT_DIRECTORY "${output}"
        OUTPUT_NAME "${target}" PREFIX "" DEBUG_POSTFIX "")

    # Resolve the final output directory after the viewer has attached its plugins.
    set(directory "$<TARGET_FILE_DIR:${target}>")
    set(copy_commands)
    get_target_property(source_dir ${target} SOURCE_DIR)
    foreach(resource IN LISTS package_RESOURCES)
        cmake_path(NORMAL_PATH resource)
        string(REGEX REPLACE "/+$" "" resource "${resource}")
        if(IS_ABSOLUTE "${resource}" OR resource MATCHES "^(\\.\\.(/|$)|\\.$|$)" OR
           NOT EXISTS "${source_dir}/${resource}")
            message(FATAL_ERROR "${target}: expected a resource relative to the plugin source directory: ${resource}")
        endif()
        set_property(TARGET ${target} APPEND PROPERTY ALCOR_PLUGIN_RESOURCES "${resource}")
        if(IS_DIRECTORY "${source_dir}/${resource}")
            set(copy copy_directory)
            if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
                set(copy copy_directory_if_different)
            endif()
        else()
            cmake_path(GET resource PARENT_PATH parent)
            list(APPEND copy_commands COMMAND "${CMAKE_COMMAND}" -E make_directory "${directory}/${parent}")
            set(copy copy_if_different)
        endif()
        list(APPEND copy_commands COMMAND "${CMAKE_COMMAND}" -E ${copy}
            "${source_dir}/${resource}" "${directory}/${resource}")
    endforeach()
    if(copy_commands)
        # Resource-only edits must also be picked up when the linker has nothing to do.
        add_custom_target(${target}_resources ${copy_commands} VERBATIM)
        add_dependencies(${target} ${target}_resources)
    endif()

    # In-tree plugins are installed with the viewer's Runtime component.
    get_target_property(external_sdk Alcor::SDK IMPORTED)
    if(external_sdk)
        alcor_install_plugin(${target} extensions COMPONENT Example)
    endif()
endfunction()
