disksense_add_test(test_mft SOURCES test_mft.cpp LIBRARIES core_scan)
disksense_add_test(test_scanner
    SOURCES test_contents.cpp test_metadata.cpp test_report.cpp test_walk.cpp
    LIBRARIES core_scan lib_chash test_support doctest_main Threads::Threads
)
if(NOT WIN32)
    disksense_add_test(test_scanner_system
        SOURCES test_scanner_system.cpp
        LIBRARIES core_scan lib_utils test_support doctest_main
    )
    foreach(function IN ITEMS openat __openat_2 pread readdir statx)
        target_link_options(test_scanner_system PRIVATE LINKER:--wrap=${function})
    endforeach()
endif()
