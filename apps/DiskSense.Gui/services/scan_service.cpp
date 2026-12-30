#include "services/scan_service.h"

#include <algorithm>
#include <atomic>
#include <system_error>
#include <utility>

#include <QDir>

#include "libs/utils/utils.h"
#include "services/preferences.h"
#include "services/require_folder.h"

// A scan while it is in progress. The window and the thread that scans share it
struct ScanService::Run {
    explicit Run(const ScanRequest& r)
        : request(r) {}

    const ScanRequest request;
    Scanner scanner;
    std::atomic<bool> cancelled = false;
    std::atomic<quint64> files = 0;
    std::atomic<quint64> bytes = 0;
    QString error; // The thread that scans writes it before it ends, and the window reads it after
};

static std::string systemPath(const QString& path) { return QDir::toNativeSeparators(path).toStdString(); }

// How the paths inside the folder begin. Without the separator at the end, those in /data/older would look like they
// were in /data/old
static std::string inside(const QString& folder) { return systemPath(folder.endsWith('/') ? folder : folder + '/'); }

static ScanOptions withFilters(ScanOptions options, const ScanFilters& filters) {
    options.excludePaths.clear();
    for (const QString& folder : filters.excludedFolders)
        options.excludePaths.push_back(inside(folder));
    options.includeExtensions.clear();
    for (const QString& type : filters.fileTypes)
        options.includeExtensions.push_back(type.toStdString());
    options.minFileSize = filters.minFileSize;
    options.maxFileSize = filters.maxFileSize;
    return options;
}

// Whether these options could leave out a file of the folder
static bool canLeaveOut(const ScanOptions& options, const QString& folder) {
    const std::string scanned = inside(folder);
    return !options.includeExtensions.empty() || options.minFileSize > 0 || options.maxFileSize > 0 ||
           std::any_of(options.excludePaths.begin(), options.excludePaths.end(), [&scanned](const std::string& path) {
               return path.starts_with(scanned) || scanned.starts_with(path);
           });
}

ScanService::ScanService(const std::filesystem::path& dataFolder, const Preferences& preferences, QObject* parent)
    : QObject(parent)
    , m_preferences(preferences)
    , m_index(dataFolder.string())
    , m_lastResult(m_index) {
    m_worker.setMaxThreadCount(1);
    m_clock.setInterval(100);
    connect(&m_clock, &QTimer::timeout, this, [this] {
        // The scanner forgets the order to stop when it arrives just before it begins, so it is repeated
        if (m_run->cancelled)
            m_run->scanner.cancel();
        emit progressed(m_run->files, m_run->bytes);
    });
}

ScanService::~ScanService() {
    if (m_run)
        m_run->cancelled = true;
    do {
        if (m_run)
            m_run->scanner.cancel();
    } while (!m_worker.waitForDone(20));
}

bool ScanService::start(const ScanRequest& request) {
    if (m_state == State::Scanning || m_next)
        return false;
    if (m_state == State::Cancelling || m_isEnding)
        m_next = request;
    else
        begin(request);
    return true;
}

void ScanService::cancel() {
    m_next.reset();
    if (m_state != State::Scanning)
        return;
    m_state = State::Cancelling;
    m_run->cancelled = true;
    m_run->scanner.cancel();
    emit stateChanged(m_state);
}

void ScanService::record(const std::vector<ScanEvent>& changes) {
    m_worker.start([this, changes] {
        for (const ScanEvent& change : changes) {
            if (change.type == ScanEventType::FileRemoved)
                m_index.removePath(change.fileEntry.fullPath);
            else
                m_index.put(change.fileEntry);
        }
        m_index.flush();
        QMetaObject::invokeMethod(&m_lastResult, &LastResult::changed, Qt::QueuedConnection);
    });
}

void ScanService::begin(const ScanRequest& request) {
    ScanRequest filtered = request;
    // Without redundant parts, because the paths in the index begin with this one
    filtered.folder = QDir(request.folder).absolutePath();
    filtered.options = withFilters(request.options, m_preferences.scanFilters());

    m_state = State::Scanning;
    m_run = std::make_shared<Run>(filtered);
    m_clock.start();
    m_worker.start([this, run = m_run] {
        work(*run);
        QMetaObject::invokeMethod(this, [this, run] { end(*run); }, Qt::QueuedConnection);
    });
    emit stateChanged(m_state);
    emit started(filtered);
}

void ScanService::work(Run& run) {
    const std::string folder = systemPath(run.request.folder);
    try {
        requireFolder(folder);
    } catch (const std::system_error& problem) {
        run.error = QString::fromLocal8Bit(problem.what());
        return;
    }
    run.scanner.scanVolume(folder, run.request.options, [this, &run](const ScanEvent& event) {
        if (run.cancelled) {
            run.scanner.cancel();
            return;
        }
        m_index.put(event.fileEntry);
        ++run.files;
        run.bytes += event.fileEntry.sizeLogical;
    });
    m_index.flush();
}

void ScanService::end(const Run& run) {
    using Outcome = ScanSummary::Outcome;
    ScanSummary summary;
    summary.folder = run.request.folder;
    summary.requester = run.request.requester;
    summary.outcome = run.cancelled ? Outcome::Cancelled : run.error.isEmpty() ? Outcome::Finished : Outcome::Failed;
    summary.files = run.files;
    summary.bytes = run.bytes;
    summary.filtered = canLeaveOut(run.request.options, run.request.folder);
    summary.ended = QDateTime::currentDateTime();
    summary.error = run.error;

    m_clock.stop();
    m_run.reset();
    m_state = State::Idle;
    m_lastResult.m_summary = summary;

    // On hearing this, somebody may ask for another scan. It begins when the rest have heard it too. Otherwise they
    // would hear that the new one has started before the end of this one
    m_isEnding = true;
    emit m_lastResult.changed();
    emit finished(summary);
    if (!m_next)
        emit stateChanged(m_state);
    m_isEnding = false;
    if (const auto next = std::exchange(m_next, std::nullopt))
        begin(*next);
}
