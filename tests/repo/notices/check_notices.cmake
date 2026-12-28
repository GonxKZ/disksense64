# Fails when a library of third_party/ does not say where it comes from, or has a licence that nobody has read.
# Each folder has a NOTICE.md with these four lines. The licence that applies here goes first, with its SPDX name:
#
#   - Version: 2.5.3
#   - Origin: <https://github.com/doctest/doctest>
#   - License: MIT, in LICENSE.txt
#   - Used by: the tests
#
#   cmake -D THIRD_PARTY=<folder> -P check_notices.cmake

cmake_minimum_required(VERSION 3.25)

# With these, the programs can be shared under the licence of this repository. The LGPL also asks to link the library
# as a shared one.
set(accepted Apache-2.0 blessing BSD-3-Clause CC0-1.0 LGPL-3.0-only MIT)

set(problems)
file(GLOB entries ${THIRD_PARTY}/*)
foreach(folder IN LISTS entries)
    if(NOT IS_DIRECTORY ${folder})
        continue()
    endif()
    cmake_path(GET folder FILENAME name)
    if(NOT EXISTS ${folder}/NOTICE.md)
        string(APPEND problems "\n  ${name} has no NOTICE.md")
        continue()
    endif()

    file(READ ${folder}/NOTICE.md notice)
    foreach(field Version Origin License "Used by")
        if(NOT notice MATCHES "\n- ${field}: [^\n]")
            string(APPEND problems "\n  ${name}/NOTICE.md has no line \"- ${field}: ...\"")
        endif()
    endforeach()
    if(notice MATCHES "\n- License: ([^ ,\n]+)" AND NOT CMAKE_MATCH_1 IN_LIST accepted)
        string(APPEND problems "\n  ${name} has the licence ${CMAKE_MATCH_1}, which is not one of those accepted here")
    endif()

    file(GLOB_RECURSE code ${folder}/*.c ${folder}/*.cc ${folder}/*.cpp ${folder}/*.h ${folder}/*.hpp)
    file(GLOB texts ${folder}/LICENSE* ${folder}/COPYING*)
    if(code AND NOT texts)
        string(APPEND problems "\n  ${name} has copied code without the text of its licence")
    endif()
endforeach()

if(problems)
    message(FATAL_ERROR "third_party/ needs a look:${problems}")
endif()
