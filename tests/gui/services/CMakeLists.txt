foreach(service IN ITEMS background_tasks follow_task preferences run_program scan_service scan_text)
    disksense_add_test(test_${service} SOURCES test_${service}.cpp LIBRARIES gui_support)
endforeach()
