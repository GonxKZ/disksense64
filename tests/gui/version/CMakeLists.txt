add_test(NAME gui_version COMMAND DiskSense.Gui --version)
set_tests_properties(gui_version PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;LC_ALL=C.UTF-8"
    PASS_REGULAR_EXPRESSION "^DiskSense64 ${PROJECT_VERSION}\n$"
)
