add_library(core_ops STATIC cleanup.cpp dedupe.cpp secure_delete.cpp)
target_link_libraries(core_ops
    PUBLIC core_index core_model
    PRIVATE core_safety lib_chash lib_utils platform_util
)
