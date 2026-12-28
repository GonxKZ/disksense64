add_library(gui_support STATIC gui_support.cpp gui_test_main.cpp)
target_link_libraries(gui_support PUBLIC disksense_window doctest Qt6::Test test_support)
