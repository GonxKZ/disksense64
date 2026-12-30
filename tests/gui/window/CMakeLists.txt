disksense_add_test(test_window SOURCES test_window.cpp LIBRARIES gui_support)
# One for each folder, so that a new tab does not have to be counted here
file(GLOB tabs CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/apps/DiskSense.Gui/tabs/*/CMakeLists.txt)
list(LENGTH tabs tab_count)
target_compile_definitions(test_window PRIVATE TAB_COUNT=${tab_count})

disksense_add_test(test_open_window SOURCES test_open_window.cpp LIBRARIES gui_support)
disksense_add_test(test_safety_banner SOURCES test_safety_banner.cpp LIBRARIES gui_support)

# It measures how long the window takes to answer, so it runs alone
disksense_add_test(test_responsiveness SOURCES test_responsiveness.cpp LIBRARIES gui_support)
set_tests_properties(test_responsiveness PROPERTIES RUN_SERIAL ON TIMEOUT 400)

# A tab and two dialogs that only this test has. Their folders are like those of the program, and nothing else knows
# of them.
add_library(sample_window INTERFACE)
set(DISKSENSE_WINDOW sample_window)
add_subdirectory(sample_tab)
add_subdirectory(sample_dialog)
add_subdirectory(sample_off_dialog)
disksense_add_test(test_registry SOURCES test_registry.cpp LIBRARIES gui_support sample_window)
