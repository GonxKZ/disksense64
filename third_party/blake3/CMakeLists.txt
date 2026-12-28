set(sources blake3.c blake3_dispatch.c blake3_portable.c)

# Each file for a set of instructions is built with them on. blake3_dispatch.c only calls the ones that the processor
# has, so the programs also run where they are missing.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    list(APPEND sources blake3_sse2.c blake3_sse41.c)
    if(MINGW)
        # GCC does not align the stack of 64-bit Windows as these two need, and the program could crash:
        # https://gcc.gnu.org/bugzilla/show_bug.cgi?id=54412
        set(definitions BLAKE3_NO_AVX2 BLAKE3_NO_AVX512)
    else()
        list(APPEND sources blake3_avx2.c blake3_avx512.c)
    endif()
    if(MSVC)
        set_source_files_properties(blake3_avx2.c PROPERTIES COMPILE_OPTIONS /arch:AVX2)
        set_source_files_properties(blake3_avx512.c PROPERTIES COMPILE_OPTIONS /arch:AVX512)
    else()
        set_source_files_properties(blake3_sse2.c PROPERTIES COMPILE_OPTIONS -msse2)
        set_source_files_properties(blake3_sse41.c PROPERTIES COMPILE_OPTIONS -msse4.1)
        set_source_files_properties(blake3_avx2.c PROPERTIES COMPILE_OPTIONS -mavx2)
        set_source_files_properties(blake3_avx512.c PROPERTIES COMPILE_OPTIONS "-mavx512f;-mavx512vl")
    endif()
else()
    set(definitions
        BLAKE3_NO_SSE2 BLAKE3_NO_SSE41 BLAKE3_NO_AVX2 BLAKE3_NO_AVX512 # 32-bit x86
        BLAKE3_USE_NEON=0 # ARM
    )
endif()

add_library(blake3 STATIC ${sources})
target_compile_definitions(blake3 PRIVATE ${definitions})
target_compile_options(blake3 PRIVATE -w) # no warnings about code that is copied without changes

if(ENABLE_TESTING)
    # The same code, but a test can choose the instructions. A program only uses the best ones of its processor.
    add_library(blake3_testing STATIC ${sources})
    target_compile_definitions(blake3_testing PRIVATE ${definitions} BLAKE3_TESTING)
    target_compile_options(blake3_testing PRIVATE -w)
endif()
