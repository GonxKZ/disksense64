# Written with POSIX functions, so it is not built for Windows
if(WIN32)
    return()
endif()

add_library(lib_yara STATIC yara.c rules.c scanner.c)
target_compile_definitions(lib_yara PRIVATE _GNU_SOURCE)
