# What every target of the project is compiled and linked with.

set(CMAKE_COMPILE_WARNING_AS_ERROR ${ENABLE_WERROR})
if(MSVC)
    add_compile_options(/W4 /permissive- /guard:cf)
    add_link_options(/guard:cf)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    # Windows 10, wide-character functions and no min() and max() macros
    add_compile_definitions(_WIN32_WINNT=0x0A00 UNICODE _UNICODE NOMINMAX)
endif()

if(ENABLE_SANITIZERS STREQUAL "address")
    set(sanitizers -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
elseif(ENABLE_SANITIZERS STREQUAL "thread")
    set(sanitizers -fsanitize=thread)
elseif(ENABLE_SANITIZERS)
    message(FATAL_ERROR "ENABLE_SANITIZERS is \"${ENABLE_SANITIZERS}\". It has to be OFF, address or thread.")
endif()
add_compile_options(${sanitizers})
add_link_options(${sanitizers})

include(CheckPIESupported)
check_pie_supported()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Asked for here because not every distribution turns them on by itself
    add_compile_options(
        -fstack-protector-strong
        "$<$<CONFIG:Release>:-U_FORTIFY_SOURCE;-D_FORTIFY_SOURCE=3>"
    )
    add_link_options(LINKER:-z,relro,-z,now)
endif()
