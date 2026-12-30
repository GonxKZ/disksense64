disksense_add_test(test_dedupe_hash SOURCES test_dedupe_hash.cpp LIBRARIES core_ops)
disksense_add_test(test_dedupe_safety SOURCES test_dedupe_safety.cpp LIBRARIES core_ops core_safety)
disksense_add_test(test_scanned_files
    SOURCES test_scanned_files.cpp
    LIBRARIES core_ops core_scan test_support doctest_main
)
