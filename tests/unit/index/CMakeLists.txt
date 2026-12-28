add_library(index_support STATIC index_support.cpp)
target_link_libraries(index_support PUBLIC core_index doctest_main test_support)

disksense_add_test(test_index SOURCES test_index.cpp LIBRARIES index_support Threads::Threads)
disksense_add_test(test_index_saved SOURCES test_index_saved.cpp LIBRARIES index_support)
disksense_add_test(test_index_scans SOURCES test_index_scans.cpp LIBRARIES index_support)
disksense_add_test(test_index_queries SOURCES test_index_queries.cpp LIBRARIES index_support Threads::Threads)
disksense_add_test(test_index_programs SOURCES test_index_programs.cpp LIBRARIES cli_support)
disksense_add_test(test_name_filter SOURCES test_name_filter.cpp LIBRARIES core_index doctest_main)
if(NOT WIN32) # It uses fork() and the permissions of Unix
    disksense_add_test(test_index_failures SOURCES test_index_failures.cpp LIBRARIES index_support sqlite Threads::Threads)
endif()
