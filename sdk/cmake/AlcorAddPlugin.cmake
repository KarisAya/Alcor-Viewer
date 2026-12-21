function(alcor_add_plugin target entry manifest)
    qt6_add_plugin(${target} SHARED "${entry}" "${manifest}" ${ARGN})
    set_target_properties(${target} PROPERTIES AUTOMOC ON PREFIX "")
    # The entry point includes the moc output that embeds the JSON metadata.
    cmake_path(ABSOLUTE_PATH manifest NORMALIZE)
    set_property(SOURCE "${entry}" APPEND PROPERTY OBJECT_DEPENDS "${manifest}")
    target_link_libraries(${target} PRIVATE Alcor::SDK)
endfunction()
