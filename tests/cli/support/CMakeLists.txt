add_library(cli_support STATIC cli.cpp)
target_compile_definitions(cli_support PRIVATE DISKSENSE_CLI="$<TARGET_FILE:DiskSense.Cli>")
target_link_libraries(cli_support PUBLIC doctest_main test_support)
add_dependencies(cli_support DiskSense.Cli)
