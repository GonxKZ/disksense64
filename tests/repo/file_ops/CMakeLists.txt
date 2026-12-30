# Only a build with the window on Linux compiles the code of the two programs
if(NOT ENABLE_GUI OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

disksense_add_test(test_file_ops SOURCES test_file_ops.cpp file_calls.cpp LIBRARIES doctest_main test_support)
target_compile_definitions(test_file_ops PRIVATE
    REPOSITORY="${PROJECT_SOURCE_DIR}"
    COMPILE_COMMANDS="${PROJECT_BINARY_DIR}/compile_commands.json"
)
