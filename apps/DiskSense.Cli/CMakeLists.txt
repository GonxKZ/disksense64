add_executable(DiskSense.Cli main.cpp)
target_compile_definitions(DiskSense.Cli PRIVATE DISKSENSE_VERSION="${PROJECT_VERSION}")
target_link_libraries(DiskSense.Cli PRIVATE core_cleanup core_index core_model core_ops core_scan lib_utils platform_util)
