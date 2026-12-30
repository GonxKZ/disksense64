disksense_add_test(test_utils SOURCES test_utils.cpp LIBRARIES lib_utils)
disksense_add_test(test_files SOURCES test_files.cpp LIBRARIES lib_utils test_support doctest_main Threads::Threads)
if(NOT WIN32)
    disksense_add_test(test_interrupted_reads
        SOURCES test_interrupted_reads.cpp
        LIBRARIES lib_utils test_support doctest_main
    )
    target_link_options(test_interrupted_reads PRIVATE LINKER:--wrap=pread)
endif()
