add_library(core_actions STATIC actions.cpp history.cpp journal.cpp steps.cpp work.cpp)
target_link_libraries(core_actions
    PUBLIC platform_util
    PRIVATE core_safety
)
