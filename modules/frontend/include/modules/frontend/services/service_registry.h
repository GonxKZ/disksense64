#ifndef MODULES_FRONTEND_SERVICES_SERVICE_REGISTRY_H
#define MODULES_FRONTEND_SERVICES_SERVICE_REGISTRY_H

#include <QString>

namespace modules::frontend::services {

class ScanStatusProvider {
public:
    virtual ~ScanStatusProvider() = default;

    virtual QString activePath() const = 0;
    virtual bool isScanning() const = 0;
    virtual int progressValue() const = 0;
    virtual QString statusMessage() const = 0;
};

class ReportLauncher {
public:
    virtual ~ReportLauncher() = default;

    virtual void openReport(const QString& identifier) = 0;
    virtual void exportReport(const QString& identifier, const QString& destination) = 0;
};

class AutomationController {
public:
    virtual ~AutomationController() = default;

    virtual void scheduleTask(const QString& taskId) = 0;
    virtual void cancelTask(const QString& taskId) = 0;
    virtual bool isTaskScheduled(const QString& taskId) const = 0;
};

struct ServiceRegistry {
    ScanStatusProvider* scanStatusProvider = nullptr;
    ReportLauncher* reportLauncher = nullptr;
    AutomationController* automationController = nullptr;
};

void register_services(const ServiceRegistry& registry);
ServiceRegistry current_services();

} // namespace modules::frontend::services

#endif // MODULES_FRONTEND_SERVICES_SERVICE_REGISTRY_H
