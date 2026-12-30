if(NOT ENABLE_GUI)
    return()
endif()

set(CMAKE_AUTOMOC ON)
foreach(name IN ITEMS
    chart_widget folder_picker progress_row results_display sunburst_widget text treemap_widget wrapped_label
)
    disksense_add_test(test_${name} SOURCES test_${name}.cpp LIBRARIES modules_frontend Qt6::Test)
endforeach()
