#ifndef MODULES_FRONTEND_FRONTEND_API_H
#define MODULES_FRONTEND_FRONTEND_API_H

/**
 * \file frontend_api.h
 * Lightweight façade for upcoming GUI services. The concrete implementations
 * live in the Qt-driven application today; this header allows other modules to
 * reference the contracts while we migrate code.
 */

#ifdef __cplusplus
extern "C" {
#endif

/** High-level roles a frontend presenter can initiate. */
typedef enum {
    FRONTEND_ROLE_MAIN_WINDOW = 0,
    FRONTEND_ROLE_DASHBOARD = 1,
    FRONTEND_ROLE_REPORT_VIEWER = 2
} frontend_role_t;

/**
 * Basic information exposed by the frontend module about available presenters.
 * Concrete structs will be expanded as the refactor progresses.
 */
typedef struct {
    frontend_role_t role;
    const char* description;
} frontend_presenter_info_t;

/**
 * Query the frontend module for known presenters.
 *
 * @param out_infos Pointer that will receive an array owned by the caller.
 * @param capacity Maximum entries the caller can store.
 * @return Number of presenter entries written.
 */
static inline size_t frontend_enumerate_presenters(frontend_presenter_info_t* out_infos, size_t capacity) {
    (void)out_infos;
    (void)capacity;
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif // MODULES_FRONTEND_FRONTEND_API_H
