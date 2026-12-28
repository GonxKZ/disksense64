#ifndef CORE_MONITOR_MONITOR_H
#define CORE_MONITOR_MONITOR_H

#include <functional>
#include <string>
#include <atomic>
#include <thread>
#include "core/scan/scanner.h"

// Cross-platform incremental monitor for filesystem changes.
// Windows: USN Journal (FSCTL_READ_USN_JOURNAL)
// Linux: inotify (recursive watches)
// macOS: (stub/no-op for now)

class FsMonitor {
public:
    FsMonitor();
    ~FsMonitor();

    // Start monitoring a given root path. For Windows NTFS, pass e.g. "C:\\".
    // Emits ScanEvent(FileAdded/FileRemoved) via callback.
    bool start(const std::string& rootPath, std::function<void(const ScanEvent&)> onEvent);
    void stop();
    bool running() const { return m_running.load(); }

private:
    std::atomic<bool> m_running;
    std::thread m_thread;
    std::string m_root;
    std::function<void(const ScanEvent&)> m_cb;

    void run();
};

#endif // CORE_MONITOR_MONITOR_H
