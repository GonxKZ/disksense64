add_library(gui_support STATIC gui_support.cpp gui_test_main.cpp page_check.cpp)
target_link_libraries(gui_support PUBLIC disksense_window doctest Qt6::Test test_support)

disksense_add_test(test_page_check SOURCES test_page_check.cpp LIBRARIES gui_support)
