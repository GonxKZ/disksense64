# Frontend module now exposes concrete widgets while keeping headers stable.

add_library(modules_frontend_widgets
    widgets/treemap_widget.cpp
    include/modules/frontend/widgets/treemap_widget.h
    widgets/results_display.cpp
    include/modules/frontend/widgets/results_display.h
    widgets/visualization_widget.cpp
    include/modules/frontend/widgets/visualization_widget.h
    widgets/sunburst_widget.cpp
    include/modules/frontend/widgets/sunburst_widget.h
    services/service_registry.cpp
    include/modules/frontend/services/service_registry.h
)

target_include_directories(modules_frontend_widgets
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(modules_frontend_widgets
    PUBLIC
        Qt6::Widgets
        Qt6::Gui
        Qt6::OpenGL
        Qt6::OpenGLWidgets
        modules::analytics
)

add_library(modules::frontend_components ALIAS modules_frontend_widgets)
