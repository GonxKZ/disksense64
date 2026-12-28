add_library(platform_util STATIC paths.cpp trash.cpp)

if(WIN32)
    foreach(library IN ITEMS ole32 propsys shell32)
        add_library(windows::${library} INTERFACE IMPORTED)
        set_target_properties(windows::${library} PROPERTIES IMPORTED_LIBNAME ${library})
        target_link_libraries(platform_util PRIVATE windows::${library})
    endforeach()
endif()
