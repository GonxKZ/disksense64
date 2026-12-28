add_library(core_monitor STATIC monitor.cpp)
target_link_libraries(core_monitor
    PUBLIC core_scan Threads::Threads
    PRIVATE lib_utils
)
