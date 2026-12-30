disksense_add_test(test_actions SOURCES test_actions.cpp LIBRARIES core_actions doctest_main test_support)
if(NOT WIN32)
    foreach(name IN ITEMS test_actions_linux test_cut test_intruder)
        disksense_add_test(${name} SOURCES ${name}.cpp LIBRARIES core_actions doctest_main test_support)
        # They repeat each operation as many times as steps it has, or with eight threads: seconds in a computer that
        # does nothing else, and minutes in a busy one or with the sanitizers
        set_tests_properties(${name} PROPERTIES TIMEOUT 600)
    endforeach()
endif()
