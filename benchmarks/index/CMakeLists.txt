add_executable(index_benchmark index_benchmark.cpp)
target_link_libraries(index_benchmark PRIVATE core_index test_support)

# The tests only check that it still runs and finds what it should. To measure, run it by hand without the number.
disksense_register_test(index_benchmark index_benchmark 20000)
