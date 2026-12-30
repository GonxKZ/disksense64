add_library(core_scan STATIC scanner.cpp open_folder_linux.cpp open_folder_windows.cpp win_mft.cpp)
target_link_libraries(core_scan
    PUBLIC core_model
    PRIVATE lib_chash lib_utils platform_util
)
