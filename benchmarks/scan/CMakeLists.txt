add_executable(scan_benchmark scan_benchmark.cpp)
target_link_libraries(scan_benchmark PRIVATE core_index core_scan test_support)

# The tests only check that it still runs and finds every file. To measure, run it by hand with more files.
disksense_register_test(scan_benchmark scan_benchmark 200)
