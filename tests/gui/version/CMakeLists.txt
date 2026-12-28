disksense_register_test(gui_version DiskSense.Gui --version)
set_tests_properties(gui_version PROPERTIES PASS_REGULAR_EXPRESSION "^DiskSense64 ${PROJECT_VERSION}\n$")
