add_library(core_index STATIC lsm_index.cpp lsm_index_impl.cpp memtable.cpp sstable.cpp)
target_link_libraries(core_index
    PUBLIC core_model
    PRIVATE lib_utils Threads::Threads
)
