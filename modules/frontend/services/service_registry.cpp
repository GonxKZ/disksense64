#include "modules/frontend/services/service_registry.h"

#include <mutex>

namespace modules::frontend::services {

namespace {
ServiceRegistry g_services;
std::mutex g_servicesMutex;
} // namespace

void register_services(const ServiceRegistry& registry) {
    std::lock_guard<std::mutex> guard(g_servicesMutex);
    g_services = registry;
}

ServiceRegistry current_services() {
    std::lock_guard<std::mutex> guard(g_servicesMutex);
    return g_services;
}

} // namespace modules::frontend::services
