# Runs a program in a home, a data folder and a temporary folder of its own, empty every time.
# No test can reach the files, the settings or the trash of whoever runs it, or what another test left behind.
#
#   cmake -D SANDBOX=<folder> -P run_isolated.cmake -- <program> [<argument>...]

file(REMOVE_RECURSE ${SANDBOX})
foreach(folder IN ITEMS home data config cache state runtime tmp)
    file(MAKE_DIRECTORY ${SANDBOX}/${folder})
endforeach()
# Qt does not accept a runtime folder that other users can read
file(CHMOD ${SANDBOX}/runtime DIRECTORY_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE)

set(ENV{HOME} ${SANDBOX}/home)
set(ENV{XDG_DATA_HOME} ${SANDBOX}/data)
set(ENV{XDG_CONFIG_HOME} ${SANDBOX}/config)
set(ENV{XDG_CACHE_HOME} ${SANDBOX}/cache)
set(ENV{XDG_STATE_HOME} ${SANDBOX}/state)
set(ENV{XDG_RUNTIME_DIR} ${SANDBOX}/runtime)
set(ENV{TMPDIR} ${SANDBOX}/tmp)
set(ENV{LC_ALL} C.UTF-8)
set(ENV{QT_QPA_PLATFORM} offscreen)
unset(ENV{DISKSENSE_ALLOW_DELETE})

set(command)
set(is_command FALSE)
math(EXPR last "${CMAKE_ARGC} - 1")
foreach(i RANGE ${last})
    if(is_command)
        list(APPEND command ${CMAKE_ARGV${i}})
    elseif(CMAKE_ARGV${i} STREQUAL "--")
        set(is_command TRUE)
    endif()
endforeach()

execute_process(COMMAND ${command} WORKING_DIRECTORY ${SANDBOX}/tmp RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "It ended with: ${result}")
endif()
