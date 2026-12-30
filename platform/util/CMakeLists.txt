# Each file ending in _linux or _windows is empty in the other system
add_library(platform_util STATIC
    files.cpp
    files_linux.cpp
    files_windows.cpp
    paths.cpp
    trash.cpp
    trash_linux.cpp
    trash_windows.cpp
)

if(WIN32)
    foreach(library IN ITEMS ole32 shell32)
        add_library(windows::${library} INTERFACE IMPORTED)
        set_target_properties(windows::${library} PROPERTIES IMPORTED_LIBNAME ${library})
        target_link_libraries(platform_util PRIVATE windows::${library})
    endforeach()
endif()

# The tests of this library use several threads, and two of them can spoil a counter of the coverage. With a counter
# below zero there is no report.
if(CMAKE_CXX_FLAGS MATCHES "--coverage")
    target_compile_options(platform_util PUBLIC -fprofile-update=atomic)
endif()
