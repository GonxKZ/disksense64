#include "watch/watch_box.h"

#include <cerrno>
#include <system_error>

#include <QDir>

#ifdef __linux__
#include <sys/inotify.h>
#include <unistd.h>
#endif

#include "core/monitor/monitor.h"
#include "services/services.h"

// Why the system does not let the program watch anything, or nothing if it does. The monitor does not say it: when
// it cannot begin, it ends the whole program.
static QString obstacle() {
#ifdef __linux__
    const int descriptor = inotify_init1(IN_CLOEXEC);
    if (descriptor < 0)
        return QString::fromLocal8Bit(std::system_category().message(errno));
    close(descriptor);
#endif
    return {};
}

WatchBox::WatchBox(Services& services, QWidget* parent)
    : QCheckBox(tr("&Live monitor changes"), parent)
    , m_services(services) {
    setToolTip(tr("Follow what changes in the directory after scanning it"));
    m_clock.setInterval(200);
    connect(&m_clock, &QTimer::timeout, this, &WatchBox::takeChanges);
    connect(this, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked)
            start();
        else
            stop();
    });
}

WatchBox::~WatchBox() {
    // The tab that listens is being destroyed too
    blockSignals(true);
    stop();
}

void WatchBox::setFolder(const QString& folder) {
    if (folder == m_folder && m_monitor)
        return;
    stop();
    m_folder = folder;
    if (isChecked())
        start();
}

void WatchBox::start() {
    if (m_folder.isEmpty())
        return;
    if (const QString reason = obstacle(); !reason.isEmpty()) {
        setChecked(false);
        emit reported({tr("The changes cannot be watched: %1").arg(reason)});
        return;
    }
    m_changes = std::make_shared<Changes>();
    m_monitor = std::make_unique<FsMonitor>();
    m_monitor->start(QDir::toNativeSeparators(m_folder).toStdString(), [changes = m_changes](const ScanEvent& event) {
        const std::lock_guard lock(changes->mutex);
        changes->events.push_back(event);
    });
    m_clock.start();
    emit reported({tr("Watching %1").arg(m_folder)});
}

void WatchBox::stop() {
    if (!m_monitor)
        return;
    m_clock.stop();
    takeChanges();
    // It stops when it has gone through the whole folder, and the window cannot wait for that. The work owns it, so
    // it is stopped even if the task is cancelled before it begins
    m_services.tasks.run(
        this,
        [monitor = std::shared_ptr<FsMonitor>(std::move(m_monitor))](TaskControl&) {
            monitor->stop();
            return true;
        },
        [](bool) {});
    emit reported({tr("%1 is no longer watched").arg(m_folder)});
}

void WatchBox::takeChanges() {
    std::vector<ScanEvent> events;
    {
        const std::lock_guard lock(m_changes->mutex);
        events.swap(m_changes->events);
    }
    if (events.empty())
        return;
    m_services.scan.record(events);
    QStringList messages;
    for (const ScanEvent& event : events) {
        const QString path = QString::fromStdString(event.fileEntry.fullPath);
        messages << (event.type == ScanEventType::FileRemoved ? tr("Deleted: %1") : tr("Added: %1")).arg(path);
    }
    emit reported(messages);
}
