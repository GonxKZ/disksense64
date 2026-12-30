disksense_add_test(test_cli_examples SOURCES test_cli_examples.cpp LIBRARIES cli_support)
target_compile_definitions(test_cli_examples PRIVATE REPOSITORY="${PROJECT_SOURCE_DIR}")
