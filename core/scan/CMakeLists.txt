add_library(core_scan STATIC monitor.cpp scanner.cpp win_mft.cpp)
target_link_libraries(core_scan
    PUBLIC core_model Threads::Threads
    PRIVATE lib_chash lib_utils
)
