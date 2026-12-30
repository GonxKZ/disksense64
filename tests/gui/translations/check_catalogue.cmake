# Fails if a text of a folder of the window is not in its Spanish catalogue, <folder>_es.ts. It changes nothing in the
# project, because it works on a copy.
#
#   cmake -D LUPDATE=<program> -D SOURCES=<file with a list of files> -D FOLDER=<folder> -P check_catalogue.cmake
#
# This command, in the folder, adds what is missing to its catalogue so that somebody translates it:
#
#   lupdate . -I <project>/apps/DiskSense.Gui -no-obsolete -locations none -ts <folder>_es.ts

cmake_path(GET FOLDER FILENAME name)
cmake_path(SET project NORMALIZE ${CMAKE_CURRENT_LIST_DIR}/../../..)
set(copy ${CMAKE_CURRENT_BINARY_DIR}/${name}_es.ts)
if(EXISTS ${FOLDER}/${name}_es.ts)
    file(COPY ${FOLDER}/${name}_es.ts DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
endif()

execute_process(
    COMMAND ${LUPDATE} -silent -no-obsolete -locations none -target-language es -I ${project}/apps/DiskSense.Gui
        -I ${project}/modules/frontend/include @${SOURCES} -ts ${copy}
    COMMAND_ERROR_IS_FATAL ANY
)

file(READ ${copy} texts)
string(REGEX MATCHALL "<source>[^<]*</source>[^<]*<translation type=\"unfinished\"" missing "${texts}")
if(missing)
    string(REGEX REPLACE "<source>([^<]*)</source>[^<]*<translation type=\"unfinished\"" "\n  \\1" missing "${missing}")
    message(FATAL_ERROR "There is no Spanish for:${missing}")
endif()
