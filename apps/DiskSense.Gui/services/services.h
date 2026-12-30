#ifndef SERVICES_SERVICES_H
#define SERVICES_SERVICES_H

#include <filesystem>

#include "services/background_tasks.h"
#include "services/last_result.h"
#include "services/preferences.h"
#include "services/scan_service.h"

// What the tabs and the dialogs work with. It is created before the window and lasts longer: when it goes, it stops
// what is in progress and waits for it, and by then no widget is left to hear of it.
struct Services {
    Services(const std::filesystem::path& folder, const QString& settingsFile)
        : dataFolder(folder)
        , preferences(settingsFile)
        , scan(folder, preferences)
        , lastResult(scan.lastResult()) {}

    // Where the program keeps its own files. It is empty if there is no home to keep them in
    const std::filesystem::path dataFolder;
    Preferences preferences;
    ScanService scan;
    const LastResult& lastResult;
    // The last one, so that it goes first: its work reads the index
    BackgroundTasks tasks;
};

#endif // SERVICES_SERVICES_H
