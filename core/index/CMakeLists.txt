add_library(core_index STATIC database.cpp file_index.cpp lsm_index.cpp name_filter.cpp)
target_link_libraries(core_index PUBLIC core_model PRIVATE sqlite)
