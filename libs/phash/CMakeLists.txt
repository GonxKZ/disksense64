# No program calls it yet: only the tests build it
if(NOT ENABLE_TESTING)
    return()
endif()

add_library(lib_phash STATIC phash.c)
if(UNIX)
    target_link_libraries(lib_phash PRIVATE -lm)
endif()
