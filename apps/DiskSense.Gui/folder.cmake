# disksense_add_window_folder(SOURCES <file>... [LIBRARIES <target>...])
#
# Builds the folder that calls it as a library of its own, gui_<folder>, and adds it to the window. The window that
# receives it is the target named in DISKSENSE_WINDOW, so that the tests can fill one of their own.
#
# It is an object library because nobody calls a tab or a dialog: they add themselves to the window. From another
# kind of library, the linker would leave out of the program what nobody calls.
function(disksense_add_window_folder)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "" "SOURCES;LIBRARIES")
    cmake_path(GET CMAKE_CURRENT_SOURCE_DIR FILENAME name)
    set(library gui_${name})
    add_library(${library} OBJECT ${arg_SOURCES})
    target_include_directories(${library} PUBLIC ${PROJECT_SOURCE_DIR}/apps/DiskSense.Gui)
    target_link_libraries(${library} PUBLIC Qt6::Widgets ${arg_LIBRARIES})
    # An object library gives its objects only to who links it directly, so they are named apart
    target_link_libraries(${DISKSENSE_WINDOW} INTERFACE ${library} $<TARGET_OBJECTS:${library}>)
endfunction()
