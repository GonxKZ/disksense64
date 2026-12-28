add_library(core_cleanup STATIC cleanup.cpp secure_delete.cpp)
target_link_libraries(core_cleanup PRIVATE core_safety platform_util)
