if(NOT ENABLE_GUI)
    return()
endif()

set(CMAKE_AUTOMOC ON)
add_library(core_gfx STATIC charts.cpp treemap.cpp)
target_link_libraries(core_gfx PUBLIC core_model Qt6::Widgets)
