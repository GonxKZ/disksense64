# Two programs use the same vectors
add_library(blake3_vectors STATIC blake3_vectors.cpp)
target_compile_definitions(blake3_vectors PRIVATE BLAKE3_VECTORS_FILE="${CMAKE_CURRENT_SOURCE_DIR}/blake3_vectors.txt")

disksense_add_test(test_blake3 SOURCES test_blake3.cpp LIBRARIES lib_chash blake3_vectors doctest_main)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    disksense_add_test(test_blake3_instructions
        SOURCES test_blake3_instructions.cpp
        LIBRARIES blake3_testing blake3_vectors doctest_main
    )
endif()

find_program(SHA256SUM sha256sum)
if(SHA256SUM)
    disksense_register_test(blake3_copy ${CMAKE_COMMAND} -E chdir ${PROJECT_SOURCE_DIR}/third_party/blake3
        ${SHA256SUM} --check --quiet SHA256SUMS
    )
endif()

disksense_add_test(test_sha256 SOURCES test_sha256.cpp LIBRARIES lib_chash)
