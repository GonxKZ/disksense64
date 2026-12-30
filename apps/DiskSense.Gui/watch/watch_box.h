#ifndef WATCH_WATCH_BOX_H
#define WATCH_WATCH_BOX_H

#include <memory>
#include <mutex>
#include <vector>

#include <QCheckBox>
#include <QStringList>
#include <QTimer>

#include "core/scan/scanner.h"

class FsMonitor;
struct Services;

// While it is checked, it watches the last folder that has been scanned and writes in the index what changes there
class WatchBox : public QCheckBox {
    Q_OBJECT

public:
    explicit WatchBox(Services& services, QWidget* parent = nullptr);
    ~WatchBox() override;

    // The folder that has just been scanned. Until there is one, there is nothing to watch
    void setFolder(const QString& folder);

signals:
    // What has happened, one line for each thing
    void reported(const QStringList& messages);

private:
    // What the thread that watches has seen and the window has not read yet
    struct Changes {
        std::mutex mutex;
        std::vector<ScanEvent> events;
    };

    void start();
    void stop();
    void takeChanges();

    Services& m_services;
    QString m_folder;
    std::unique_ptr<FsMonitor> m_monitor;
    std::shared_ptr<Changes> m_changes;
    QTimer m_clock;
};

#endif // WATCH_WATCH_BOX_H
