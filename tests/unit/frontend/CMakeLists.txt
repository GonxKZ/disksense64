if(NOT ENABLE_GUI)
    return()
endif()

set(CMAKE_AUTOMOC ON)
foreach(widget IN ITEMS chart_widget results_display sunburst_widget treemap_widget)
    disksense_add_test(test_${widget} SOURCES test_${widget}.cpp LIBRARIES modules_frontend Qt6::Test)
endforeach()
