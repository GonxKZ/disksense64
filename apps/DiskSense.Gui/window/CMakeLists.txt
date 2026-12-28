disksense_add_window_folder(
    SOURCES mainwindow.cpp
    LIBRARIES
        core_cleanup core_gfx core_index core_monitor core_ops core_safety core_scan lib_utils lib_yara
        modules_frontend platform_util
)
target_include_directories(gui_window PRIVATE ${PROJECT_SOURCE_DIR}/include)

# Qt links the .qm files into every program that uses the library
qt_add_translations(gui_window
    TS_FILES
        ${PROJECT_SOURCE_DIR}/translations/disksense_en.ts
        ${PROJECT_SOURCE_DIR}/translations/disksense_es.ts
    RESOURCE_PREFIX /translations
)
