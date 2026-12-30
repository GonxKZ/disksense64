set(CMAKE_AUTOMOC ON)
include(folder.cmake)

# Everything but main() is a library, so that the tests can open the window. A new tab or dialog only needs its own
# folder, with its recipe: there is no list of them to edit.
add_library(disksense_window INTERFACE)
set(DISKSENSE_WINDOW disksense_window)
add_subdirectory(services)
add_subdirectory(theme)
add_subdirectory(watch)
add_subdirectory(window)
disksense_add_subfolders(tabs)
disksense_add_subfolders(dialogs)

add_executable(DiskSense.Gui main.cpp)
set_target_properties(DiskSense.Gui PROPERTIES WIN32_EXECUTABLE ON)
target_compile_definitions(DiskSense.Gui PRIVATE DISKSENSE_VERSION="${PROJECT_VERSION}")
target_link_libraries(DiskSense.Gui PRIVATE disksense_window platform_i18n platform_util)
