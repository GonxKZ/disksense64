add_library(lib_chash STATIC blake3.c sha256.c)
target_link_libraries(lib_chash PUBLIC blake3)
