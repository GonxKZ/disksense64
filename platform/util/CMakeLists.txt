# Each file ending in _linux or _windows is empty in the other system
add_library(platform_util STATIC
    files.cpp
    files_linux.cpp
    files_windows.cpp
    paths.cpp
    trash.cpp
)
target_link_libraries(platform_util PRIVATE lib_utils)

if(WIN32)
    foreach(library IN ITEMS ole32 shell32)
        add_library(windows::${library} INTERFACE IMPORTED)
        set_target_properties(windows::${library} PROPERTIES IMPORTED_LIBNAME ${library})
        target_link_libraries(platform_util PRIVATE windows::${library})
    endforeach()
endif()
