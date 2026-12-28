if(NOT ENABLE_GUI)
    return()
endif()

disksense_add_test(test_charts SOURCES test_charts.cpp LIBRARIES core_gfx doctest_main)
