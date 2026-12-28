# Only a build with the window on Linux compiles everything, and only a clone knows which files are versioned
if(NOT ENABLE_GUI OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT EXISTS ${PROJECT_SOURCE_DIR}/.git)
    return()
endif()

find_package(Git REQUIRED)
disksense_register_test(check_sources ${CMAKE_COMMAND}
    -D GIT=${GIT_EXECUTABLE} -D REPOSITORY=${PROJECT_SOURCE_DIR} -D BUILD=${PROJECT_BINARY_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/check_sources.cmake
)
