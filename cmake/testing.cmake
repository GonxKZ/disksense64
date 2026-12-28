# How the programs in tests/ and benchmarks/ are built and registered.

# assert() has to keep checking in the builds that turn it off for the programs
add_compile_options($<IF:$<CXX_COMPILER_ID:MSVC>,/UNDEBUG,-UNDEBUG>)

# disksense_register_test(<name> <command> [<argument>...])
#
# Registers a target or any other program. It runs in an empty home of its own (see run_isolated.cmake) and its
# labels are the names of its folders: "ctest -L unit" runs tests/unit, and "ctest -L scan" what is in any folder
# called scan.
function(disksense_register_test name command)
    if(TARGET ${command})
        set(command $<TARGET_FILE:${command}>)
    endif()
    set(sandbox ${PROJECT_BINARY_DIR}/sandbox/${name})
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND} -D SANDBOX=${sandbox} -P ${PROJECT_SOURCE_DIR}/cmake/run_isolated.cmake
            -- ${command} ${ARGN}
    )
    cmake_path(RELATIVE_PATH CMAKE_CURRENT_SOURCE_DIR BASE_DIRECTORY ${PROJECT_SOURCE_DIR} OUTPUT_VARIABLE labels)
    string(REPLACE / ";" labels ${labels})
    set_tests_properties(${name} PROPERTIES LABELS "${labels}" TIMEOUT 120)
endfunction()

# disksense_add_test(<name> SOURCES <file>... [LIBRARIES <target>...])
#
# Builds a test program and registers it.
function(disksense_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE ${arg_LIBRARIES})
    disksense_register_test(${name} ${name})
endfunction()
