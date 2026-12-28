add_test(NAME cli_version COMMAND DiskSense.Cli --version)
set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "^DiskSense64 ${PROJECT_VERSION}\n$")
