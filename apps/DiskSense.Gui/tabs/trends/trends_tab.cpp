#include "tabs/trends/trends_tab.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "services/services.h"
#include "tabs/trends/scan_history.h"
#include "window/registry.h"

using modules::frontend::printable;

static std::filesystem::path historyIn(const std::filesystem::path& dataFolder) {
    // Without a home there is no data folder, and the name alone would be a file wherever the program has started
    return dataFolder.empty() ? dataFolder : dataFolder / "snapshots.json";
}

TrendsTab::TrendsTab(Services& services)
    : m_services(services)
    , m_file(historyIn(services.dataFolder))
    , m_folder(new QLabel())
    , m_chart(new ChartWidget(ChartFactory::Line)) {
    m_folder->setTextFormat(Qt::PlainText);
    auto* refresh = new QPushButton(tr("&Refresh Trends"));

    auto* top = new QHBoxLayout();
    top->addWidget(m_folder, 1);
    top->addWidget(refresh);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(m_chart, 1);

    connect(refresh, &QPushButton::clicked, this, &TrendsTab::refresh);
    connect(&services.scan, &ScanService::finished, this, &TrendsTab::addScan);
    this->refresh();
}

void TrendsTab::addScan(const ScanSummary& summary) {
    // What a cancelled scan has found says nothing of how much the folder takes up
    if (summary.outcome != ScanSummary::Outcome::Finished)
        return;
    m_services.tasks.run(
        this, [file = m_file, summary](TaskControl&) { return addToHistory(file, summary); },
        [this](bool saved) {
            if (saved)
                refresh();
            else
                m_folder->setText(tr("The scan could not be saved, so it is not here."));
        });
}

void TrendsTab::refresh() {
    m_services.tasks.run(
        this, [file = m_file](TaskControl&) { return lastFolderHistory(file); },
        [this](const std::vector<ScanPoint>& points) {
            ChartData data;
            for (const ScanPoint& point : points)
                data.addDataPoint(QLocale().toString(point.ended, QLocale::ShortFormat), double(point.bytes));
            m_chart->setChartData(data);
            m_folder->setText(points.empty() ? tr("There are no scans yet.")
                                             : tr("Size of %1 in each scan").arg(printable(points.back().folder)));
        });
}

static QString title() { return TrendsTab::tr("Trends"); }

static QWidget* create(Services& services, WindowFrame&) { return new TrendsTab(services); }

static const Registered<TabEntry> registered({"trends", 110, title, create});
