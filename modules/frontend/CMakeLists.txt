set(CMAKE_AUTOMOC ON)

add_library(modules_frontend STATIC
    include/modules/frontend/services/service_registry.h
    include/modules/frontend/widgets/chart_widget.h
    include/modules/frontend/widgets/folder_picker.h
    include/modules/frontend/widgets/progress_row.h
    include/modules/frontend/widgets/results_display.h
    include/modules/frontend/widgets/sunburst_widget.h
    include/modules/frontend/widgets/treemap_widget.h
    services/service_registry.cpp
    text.cpp
    widgets/chart_widget.cpp
    widgets/folder_picker.cpp
    widgets/progress_row.cpp
    widgets/results_display.cpp
    widgets/sunburst_widget.cpp
    widgets/treemap_widget.cpp
)
target_include_directories(modules_frontend PUBLIC include)
target_link_libraries(modules_frontend
    PUBLIC core_gfx Qt6::Widgets
    PRIVATE lib_utils
)
