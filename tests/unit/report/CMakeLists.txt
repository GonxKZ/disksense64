disksense_add_test(test_report
    SOURCES test_file_list.cpp test_json_writer.cpp test_output_file.cpp test_text.cpp
    LIBRARIES core_report doctest_main test_support
)
