add_subdirectory(util)

if(ENABLE_GUI)
    set(CMAKE_AUTOMOC ON)
    add_library(platform_i18n STATIC i18n.cpp)
    target_link_libraries(platform_i18n PUBLIC Qt6::Widgets)
endif()
