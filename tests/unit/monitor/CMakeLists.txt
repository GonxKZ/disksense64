if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    disksense_add_test(test_inotify SOURCES test_inotify.cpp LIBRARIES core_monitor)
endif()
