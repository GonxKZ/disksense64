disksense_add_test(test_cli_export SOURCES test_cli_export.cpp LIBRARIES cli_program cli_support)
target_compile_definitions(test_cli_export PRIVATE READER="${CMAKE_CURRENT_SOURCE_DIR}/read_lists.py")
