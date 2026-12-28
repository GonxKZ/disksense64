if(TARGET lib_yara)
    disksense_add_test(test_yara SOURCES test_yara.cpp LIBRARIES lib_yara)
endif()
