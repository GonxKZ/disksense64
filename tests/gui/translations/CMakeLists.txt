disksense_add_test(test_translations SOURCES test_translations.cpp LIBRARIES gui_support platform_i18n)
disksense_register_test(test_check_catalogue ${CMAKE_COMMAND}
    -D LUPDATE=$<TARGET_FILE:Qt6::lupdate> -P ${CMAKE_CURRENT_SOURCE_DIR}/test_check_catalogue.cmake
)

# What each folder compiles has to be in its own Spanish catalogue. The folders are the ones that the window has, so
# there is no list of them here.
get_target_property(folders disksense_window INTERFACE_LINK_LIBRARIES)
list(FILTER folders INCLUDE REGEX "^gui_")
foreach(folder IN ITEMS modules_frontend ${folders})
    get_target_property(directory ${folder} SOURCE_DIR)
    get_target_property(sources ${folder} SOURCES)
    # Without what the build adds by itself
    list(FILTER sources INCLUDE REGEX "^[^/$].*\\.(cpp|h)$")
    list(TRANSFORM sources PREPEND ${directory}/)
    list(JOIN sources "\n" sources)
    file(CONFIGURE OUTPUT ${folder}.txt CONTENT "${sources}\n" @ONLY)
    disksense_register_test(translations_${folder} ${CMAKE_COMMAND}
        -D LUPDATE=$<TARGET_FILE:Qt6::lupdate> -D SOURCES=${CMAKE_CURRENT_BINARY_DIR}/${folder}.txt
        -D FOLDER=${directory} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_catalogue.cmake
    )
endforeach()
