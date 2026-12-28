disksense_register_test(cli_version DiskSense.Cli --version)
set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "^DiskSense64 ${PROJECT_VERSION}\n$")
