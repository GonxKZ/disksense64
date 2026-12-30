#ifndef SERVICES_SCAN_SERVICE_H
#define SERVICES_SCAN_SERVICE_H

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include <QObject>
#include <QThreadPool>
#include <QTimer>

#include "core/index/lsm_index.h"
#include "core/scan/scanner.h"
#include "services/last_result.h"

class Preferences;

struct ScanRequest {
    QString folder;
    // The name of the folder of the tab that asks for it. Only that tab tells how the scan goes
    QString requester;
    // Those that filter the files come from the settings, and take the place of the ones here
    ScanOptions options = {};
};

// Scans one folder at a time in another thread. It owns the scanner and the index: nobody else scans or writes.
//
// Except for record(), everything is called from the thread of the window, where the signals arrive too.
class ScanService : public QObject {
    Q_OBJECT

public:
    enum class State { Idle, Scanning, Cancelling };

    ScanService(const std::filesystem::path& dataFolder, const Preferences& preferences, QObject* parent = nullptr);
    // Cancels the scan in progress and waits for it
    ~ScanService() override;

    State state() const { return m_state; }
    const LastResult& lastResult() const { return m_lastResult; }

    // Scans the folder. If another scan is stopping, or somebody still has to hear that it has ended, this one begins
    // after that. If another one is in progress it does nothing and returns false.
    bool start(const ScanRequest& request);

    // Stops the scan in progress. It has not stopped until finished() says so
    void cancel();

    // Writes down in the index what has changed without a scan, in this order and in another thread. What arrives
    // during a scan is written when the scan ends, so that what it read before does not win. From any thread.
    void record(const std::vector<ScanEvent>& changes);

signals:
    // When a scan ends, LastResult::changed() and finished() go before this one. If another scan is waiting, it goes
    // from one to the other without being idle
    void stateChanged(ScanService::State state);
    void started(const ScanRequest& request);
    // Ten times per second at most
    void progressed(quint64 files, quint64 bytes);
    // Once for each scan that has started
    void finished(const ScanSummary& summary);

private:
    struct Run;

    void begin(const ScanRequest& request);
    void work(Run& run);
    void end(const Run& run);

    const Preferences& m_preferences;
    LSMIndex m_index;
    LastResult m_lastResult;
    State m_state = State::Idle;
    std::shared_ptr<Run> m_run;
    std::optional<ScanRequest> m_next;
    bool m_isEnding = false; // While everybody hears that a scan has ended
    QTimer m_clock;
    // With a single thread, what it is given is done in order
    QThreadPool m_worker;
};

#endif // SERVICES_SCAN_SERVICE_H
