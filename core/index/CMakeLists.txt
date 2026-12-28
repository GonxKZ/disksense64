add_library(core_index STATIC lsm_index.cpp)
target_link_libraries(core_index PUBLIC core_model)
