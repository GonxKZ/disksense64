# Follows check_catalogue.cmake as somebody who adds a folder to the window does: it fails, the command that it gives
# writes the catalogue and, once that is translated, it passes.
#
#   cmake -D LUPDATE=<program> -P test_check_catalogue.cmake

set(folder ${CMAKE_CURRENT_BINARY_DIR}/apps/notes)
file(WRITE ${folder}/notes_tab.cpp "QString title() { return NotesTab::tr(\"My notes\"); }\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/sources.txt "${folder}/notes_tab.cpp\n")
set(check ${CMAKE_COMMAND} -D LUPDATE=${LUPDATE} -D SOURCES=${CMAKE_CURRENT_BINARY_DIR}/sources.txt
    -D FOLDER=${folder} -P ${CMAKE_CURRENT_LIST_DIR}/check_catalogue.cmake)

execute_process(COMMAND ${check} RESULT_VARIABLE result ERROR_VARIABLE said)
if(result EQUAL 0 OR NOT said MATCHES "There is no Spanish for:[ \n]*My notes\n.*\n +([^\n]*lupdate [^\n]*)\n")
    message(FATAL_ERROR "It ended with ${result} and it said: ${said}")
endif()
set(command ${CMAKE_MATCH_1})
if(EXISTS ${folder}/notes_es.ts)
    message(FATAL_ERROR "The check has written in the folder")
endif()

execute_process(COMMAND sh -c "${command}" COMMAND_ERROR_IS_FATAL ANY)
file(READ ${folder}/notes_es.ts catalogue)
string(REPLACE "<translation type=\"unfinished\"></translation>" "<translation>Mis notas</translation>"
    catalogue "${catalogue}")
file(WRITE ${folder}/notes_es.ts "${catalogue}")

execute_process(COMMAND ${check} COMMAND_ERROR_IS_FATAL ANY)
