# The commands register themselves, so a new one is only a file in commands/. An archive would leave out the files that
# nobody mentions: that is why this is an object library. It has everything but main(), for the tests.
file(GLOB commands CONFIGURE_DEPENDS commands/*.cpp)
add_library(cli_program OBJECT command.cpp console.cpp options.cpp program.cpp ${commands})
target_compile_definitions(cli_program PRIVATE DISKSENSE_VERSION="${PROJECT_VERSION}")
target_link_libraries(cli_program
    PUBLIC core_index
    PRIVATE cli11 core_cleanup core_ops core_report core_scan lib_utils
)

add_executable(DiskSense.Cli main.cpp)
target_link_libraries(DiskSense.Cli PRIVATE cli_program platform_util)
