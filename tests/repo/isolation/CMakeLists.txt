disksense_add_test(test_isolation SOURCES test_isolation.cpp LIBRARIES doctest_main)
target_compile_definitions(test_isolation PRIVATE SANDBOX="${PROJECT_BINARY_DIR}/sandbox/test_isolation")
