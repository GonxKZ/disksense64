add_library(gui_test_main STATIC gui_test_main.cpp)
target_link_libraries(gui_test_main PUBLIC disksense_window doctest Qt6::Test test_support)
