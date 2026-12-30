add_library(cli_support STATIC cli.cpp)
target_compile_definitions(cli_support PUBLIC DISKSENSE_CLI="$<TARGET_FILE:DiskSense.Cli>")
target_link_libraries(cli_support PUBLIC doctest_main test_support PRIVATE platform_util)
add_dependencies(cli_support DiskSense.Cli)

# Without Python, the tests that read with it what the program writes are left out
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    target_compile_definitions(cli_support PUBLIC PYTHON="${Python3_EXECUTABLE}")
endif()
