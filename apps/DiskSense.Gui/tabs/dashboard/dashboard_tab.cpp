#include "tabs/dashboard/dashboard_tab.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QPushButton>
#include <QStorageInfo>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/wrapped_label.h"
#include "services/scan_text.h"
#include "services/services.h"
#include "tabs/dashboard/system_info.h"
#include "window/registry.h"
#include "window/window_frame.h"

using modules::frontend::printable;
using modules::frontend::sizeText;

// A label for what is not known until the program runs. Not as HTML, because it may have the name of a file
static QLabel* createValue(const QString& text = {}) {
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    return label;
}

DashboardTab::DashboardTab(Services& services, WindowFrame& window)
    : m_services(services)
    , m_window(window) {
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(createSystemInfo());
    layout->addWidget(createLastScan());
    layout->addWidget(createRecentScans(), 1);
    layout->addWidget(createQuickAccess());

    updateSystemInfo();
    auto* clock = new QTimer(this);
    connect(clock, &QTimer::timeout, this, &DashboardTab::updateSystemInfo);
    clock->start(30000);

    connect(&services.scan, &ScanService::finished, this, &DashboardTab::addScan);
}

QGroupBox* DashboardTab::createSystemInfo() {
    m_memory = createValue();
    m_disk = createValue();
    m_updated = createValue();

    auto* group = new QGroupBox(tr("System Information"));
    auto* layout = new QFormLayout(group);
    layout->addRow(tr("Operating System:"), createValue(QSysInfo::prettyProductName()));
    layout->addRow(tr("CPU:"), createValue(processorName()));
    layout->addRow(tr("Memory:"), m_memory);
    layout->addRow(tr("Disk Space:"), m_disk);
    layout->addRow(tr("Last updated:"), m_updated);
    return group;
}

QGroupBox* DashboardTab::createLastScan() {
    m_lastScan = createWrappedLabel(tr("There are no scans yet."));

    auto* group = new QGroupBox(tr("Quick Statistics"));
    auto* layout = new QVBoxLayout(group);
    layout->addWidget(m_lastScan);
    return group;
}

QGroupBox* DashboardTab::createRecentScans() {
    m_scans = new QTableWidget(0, 5);
    m_scans->setAccessibleName(tr("Recent Scans"));
    m_scans->setHorizontalHeaderLabels({tr("Date"), tr("Path"), tr("Status"), tr("Files"), tr("Size")});
    m_scans->horizontalHeader()->setStretchLastSection(true);
    m_scans->verticalHeader()->hide();
    m_scans->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_scans->setEditTriggers(QAbstractItemView::NoEditTriggers);
    // The tabulator goes to the next control, and the arrows move inside the table
    m_scans->setTabKeyNavigation(false);

    auto* group = new QGroupBox(tr("Recent Scans"));
    auto* layout = new QVBoxLayout(group);
    layout->addWidget(m_scans);
    return group;
}

QGroupBox* DashboardTab::createQuickAccess() {
    auto* scan = new QPushButton(tr("Scan Directory"));
    auto* settings = new QPushButton(tr("Settings"));
    auto* exportResults = new QPushButton(tr("Export Results"));
    connect(scan, &QPushButton::clicked, this, [this] {
        askForFolder(this, m_services.preferences.startFolder(),
                     [this](const QString& folder) { m_window.scan(folder); });
    });
    connect(settings, &QPushButton::clicked, this, [this] { m_window.openDialog("settings"); });
    connect(exportResults, &QPushButton::clicked, this, [this] { m_window.openDialog("export"); });

    auto* group = new QGroupBox(tr("Quick Access"));
    auto* layout = new QHBoxLayout(group);
    layout->addWidget(scan);
    layout->addWidget(settings);
    layout->addWidget(exportResults);
    layout->addStretch();
    return group;
}

void DashboardTab::updateSystemInfo() {
    const auto free = [](quint64 available, quint64 total) {
        return total == 0 ? tr("Unknown") : tr("%1 free of %2").arg(sizeText(available), sizeText(total));
    };
    const MemoryInfo memory = memoryInfo();
    const QStorageInfo disk = QStorageInfo::root();
    m_memory->setText(free(memory.available, memory.total));
    m_disk->setText(free(disk.bytesAvailable(), disk.bytesTotal()));
    m_updated->setText(QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat));
}

void DashboardTab::addScan(const ScanSummary& summary) {
    m_lastScan->setText(summaryText(summary));

    QStringList cells = {QLocale().toString(summary.ended, QLocale::ShortFormat), printable(summary.folder),
                         outcomeText(summary.outcome)};
    // A folder that could not be opened is not a folder with 0 files
    if (summary.outcome != ScanSummary::Outcome::Failed)
        cells << QLocale().toString(summary.files) << sizeText(summary.bytes);
    m_scans->insertRow(0);
    for (int column = 0; column < cells.size(); ++column)
        m_scans->setItem(0, column, new QTableWidgetItem(cells[column]));
    m_scans->resizeColumnsToContents();
}

static QString title() { return DashboardTab::tr("Dashboard"); }

static QWidget* create(Services& services, WindowFrame& window) { return new DashboardTab(services, window); }

static const Registered<TabEntry> registered({"dashboard", 10, title, create});
