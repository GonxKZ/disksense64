# Fails if a text of a folder of the window is not in its Spanish catalogue, <folder>_es.ts, and gives the command that
# adds it. It changes nothing in the project, because it works on a copy.
#
#   cmake -D LUPDATE=<program> -D SOURCES=<file with a list of files> -D FOLDER=<folder> -P check_catalogue.cmake

cmake_path(GET FOLDER FILENAME name)
file(REAL_PATH ${CMAKE_CURRENT_LIST_DIR}/../../.. project)
set(copy ${CMAKE_CURRENT_BINARY_DIR}/${name}_es.ts)
if(EXISTS ${FOLDER}/${name}_es.ts)
    file(COPY_FILE ${FOLDER}/${name}_es.ts ${copy})
endif()

set(update ${LUPDATE} -silent -no-obsolete -locations none -target-language es -I ${project}/apps/DiskSense.Gui
    -I ${project}/modules/frontend/include @${SOURCES} -ts)
execute_process(COMMAND ${update} ${copy} COMMAND_ERROR_IS_FATAL ANY)

file(READ ${copy} texts)
string(REGEX MATCHALL "<source>[^<]*</source>[^<]*<translation type=\"unfinished\"" missing "${texts}")
if(missing)
    string(REGEX REPLACE ";?<source>([^<]*)</source>[^<]*<translation type=\"unfinished\"" "\n  \\1" missing "${missing}")
    list(JOIN update " " update)
    message(FATAL_ERROR "There is no Spanish for:${missing}\n"
        "This command adds it to the catalogue, for somebody to translate it there:\n"
        "  ${update} ${FOLDER}/${name}_es.ts"
    )
endif()
