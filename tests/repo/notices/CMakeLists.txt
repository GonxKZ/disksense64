disksense_register_test(check_notices ${CMAKE_COMMAND}
    -D THIRD_PARTY=${PROJECT_SOURCE_DIR}/third_party -P ${CMAKE_CURRENT_SOURCE_DIR}/check_notices.cmake
)
