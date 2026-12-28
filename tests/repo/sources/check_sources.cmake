# Fails when a source file is neither compiled nor named in one of the lists of this folder. Whole modules stopped
# being built once and nobody noticed. The lists only get shorter: they name code that is going to be removed.
#
#   cmake -D GIT=<git> -D REPOSITORY=<folder> -D BUILD=<folder> -P check_sources.cmake
#
# Each line of a list is a path as git understands it, so it can be a folder or have an asterisk.

cmake_minimum_required(VERSION 3.25)

function(versioned_files path output)
    execute_process(
        COMMAND ${GIT} ls-files -- ${path}
        WORKING_DIRECTORY ${REPOSITORY}
        OUTPUT_VARIABLE files
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY
    )
    string(REPLACE "\n" ";" files "${files}")
    set(${output} ${files} PARENT_SCOPE)
endfunction()

set(compiled)
file(READ ${BUILD}/compile_commands.json commands)
string(JSON count LENGTH "${commands}")
math(EXPR last "${count} - 1")
foreach(i RANGE ${last})
    string(JSON file GET "${commands}" ${i} file)
    cmake_path(RELATIVE_PATH file BASE_DIRECTORY ${REPOSITORY})
    list(APPEND compiled ${file})
endforeach()

set(problems)
set(listed)
file(GLOB lists ${CMAKE_CURRENT_LIST_DIR}/*.txt)
list(FILTER lists EXCLUDE REGEX "/CMakeLists.txt$")
foreach(list IN LISTS lists)
    cmake_path(GET list FILENAME name)
    file(STRINGS ${list} paths)
    foreach(path IN LISTS paths)
        versioned_files(${path} files)
        if(NOT files)
            string(APPEND problems "\n  ${name} names ${path}, which does not exist")
        endif()
        foreach(file IN LISTS files)
            if(file IN_LIST compiled)
                string(APPEND problems "\n  ${name} names ${file}, which is compiled")
            endif()
        endforeach()
        list(APPEND listed ${files})
    endforeach()
endforeach()

versioned_files("*.c;*.cc;*.cpp;*.cxx" sources)
foreach(source IN LISTS sources)
    if(NOT source IN_LIST compiled AND NOT source IN_LIST listed)
        string(APPEND problems "\n  ${source} is not compiled")
    endif()
endforeach()

if(problems)
    message(FATAL_ERROR "The recipes and the source files do not match:${problems}")
endif()
list(LENGTH sources total)
message("${total} source files, all of them compiled or listed")
