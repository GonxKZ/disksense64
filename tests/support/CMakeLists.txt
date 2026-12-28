add_library(doctest_main STATIC doctest_main.cpp)
target_link_libraries(doctest_main PUBLIC doctest)

add_library(test_support STATIC test_support.cpp)
