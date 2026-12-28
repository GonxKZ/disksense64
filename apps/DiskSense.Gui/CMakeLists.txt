set(CMAKE_AUTOMOC ON)

# Everything but main() is a library, so that the tests can open the window
add_library(disksense_window STATIC
    theme/theme.cpp
    ui/dashboardtab.cpp
    ui/mainwindow.cpp
    ui/onboardingdialog.cpp
    ui/settingsdialog.cpp
    ui/tourwizard.cpp
    ui/trashrestoredialog.cpp
)
target_include_directories(disksense_window
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${PROJECT_SOURCE_DIR}/include
)
target_link_libraries(disksense_window
    PUBLIC core_cleanup modules_frontend platform_util Qt6::Widgets
    PRIVATE core_gfx core_index core_monitor core_ops core_safety core_scan lib_utils lib_yara platform_i18n
)

# Qt links the .qm files into every program that uses the library
qt_add_translations(disksense_window
    TS_FILES
        ${PROJECT_SOURCE_DIR}/translations/disksense_en.ts
        ${PROJECT_SOURCE_DIR}/translations/disksense_es.ts
    RESOURCE_PREFIX /translations
)

add_executable(DiskSense.Gui main.cpp)
set_target_properties(DiskSense.Gui PROPERTIES WIN32_EXECUTABLE ON)
target_compile_definitions(DiskSense.Gui PRIVATE DISKSENSE_VERSION="${PROJECT_VERSION}")
target_link_libraries(DiskSense.Gui PRIVATE disksense_window platform_i18n)
