#include "tabs/duplicates/duplicates_tab.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/ops/dedupe.h"
#include "modules/frontend/widgets/progress_row.h"
#include "services/follow_task.h"
#include "services/scan_text.h"
#include "services/services.h"
#include "watch/watch_box.h"
#include "window/registry.h"
#include "window/window_frame.h"

DuplicatesTab::DuplicatesTab(Services& services, WindowFrame& window)
    : m_services(services)
    , m_window(window)
    , m_folder(new FolderPicker(services.preferences.startFolder()))
    , m_minSize(new QSpinBox())
    , m_watch(new WatchBox(services))
    , m_scan(new QPushButton(tr("&Start Scan")))
    , m_find(new QPushButton(tr("Find D&uplicates")))
    , m_results(new ResultsDisplay()) {
    m_minSize->setRange(0, 1024 * 1024);
    m_minSize->setValue(1024);

    auto* apply = new QPushButton(tr("Apply Action"));
    apply->setEnabled(false);
    apply->setToolTip(tr("Off in this version: it could throw away a file that has no copy. "
                         "See docs/guia/duplicados.md"));

    auto* options = new QFormLayout();
    options->addRow(tr("&Min size (KB):"), m_minSize);
    options->addRow(m_watch);
    auto* buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(m_scan);
    buttons->addWidget(m_find);
    buttons->addWidget(apply);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_folder);
    layout->addLayout(options);
    layout->addWidget(m_results, 1);
    layout->addLayout(buttons);

    connect(m_scan, &QPushButton::clicked, this,
            [this] { m_folder->withFolder([this](const QString& folder) { m_window.scan(folder); }); });
    connect(m_find, &QPushButton::clicked, this, &DuplicatesTab::findDuplicates);
    connect(m_watch, &WatchBox::reported, m_results, &ResultsDisplay::addMessages);
    connect(&services.scan, &ScanService::started, this, &DuplicatesTab::showStart);
    connect(&services.scan, &ScanService::progressed, this, &DuplicatesTab::showProgress);
    connect(&services.scan, &ScanService::finished, this, &DuplicatesTab::showEnd);
    connect(m_results->progress(), &ProgressRow::cancelRequested, this, [this] {
        if (m_showsScan)
            m_services.scan.cancel();
    });
}

void DuplicatesTab::showStart(const ScanRequest& request) {
    m_showsScan = request.requester.isEmpty();
    if (!m_showsScan)
        return;
    if (m_search) {
        // From here on, the line of progress is for the scan
        disconnect(m_search, nullptr, m_results->progress(), nullptr);
        m_search->cancel();
    }
    m_window.showTab("duplicates");
    m_folder->setFolder(request.folder);
    m_scan->setEnabled(false);
    m_find->setEnabled(false);
    m_results->clear();
    m_results->addMessage(tr("Scanning %1").arg(request.folder));
    m_results->progress()->begin(progressText(m_services.scan.state(), 0, 0));
}

void DuplicatesTab::showProgress(quint64 files, quint64 bytes) {
    if (m_showsScan)
        m_results->progress()->setText(progressText(m_services.scan.state(), files, bytes));
}

void DuplicatesTab::showEnd(const ScanSummary& summary) {
    if (!m_showsScan)
        return;
    m_showsScan = false;
    m_scan->setEnabled(true);
    m_find->setEnabled(true);
    m_results->progress()->end(outcomeText(summary.outcome));
    m_results->addMessage(summaryText(summary));
    m_results->addMessages(summary.unread);
    if (summary.outcome != ScanSummary::Outcome::Failed)
        m_watch->setFolder(summary.folder);
}

void DuplicatesTab::findDuplicates() {
    DedupeOptions options;
    options.minFileSize = static_cast<uint64_t>(m_minSize->value()) * 1024;
    // The search only reads the index, but its class asks for one that it can change
    auto& index = const_cast<LSMIndex&>(m_services.lastResult.index());
    m_search = m_services.tasks.run(
        this, [&index, options](TaskControl&) { return Deduplicator(index).findDuplicates(options); },
        [this](const std::vector<DuplicateGroup>& groups) {
            m_results->addMessage(tr("Groups of equal files: %1").arg(QLocale().toString(groups.size())));
            if (groups.empty()) {
                m_results->addMessage(tr("The search for duplicates is not finished: this version finds none, even if "
                                         "there are. See docs/guia/duplicados.md"));
            }
        });
    followTask(m_search, m_results->progress(), m_find, tr("Finding duplicates..."));
}

static QString title() { return DuplicatesTab::tr("Deduplication"); }

static QWidget* create(Services& services, WindowFrame& window) { return new DuplicatesTab(services, window); }

static const Registered<TabEntry> registered({"duplicates", 20, title, create});
