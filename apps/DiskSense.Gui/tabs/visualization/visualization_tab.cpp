#include "tabs/visualization/visualization_tab.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include "services/follow_task.h"
#include "services/services.h"
#include "window/registry.h"

namespace {

// What is read from the disk at once
struct FolderData {
    std::vector<FoundFile> files;
    SunburstNode sunburst;
};

} // namespace

VisualizationTab::VisualizationTab(Services& services)
    : m_services(services)
    , m_folder(new FolderPicker(services.preferences.startFolder()))
    , m_chartType(new QComboBox())
    , m_filter(new QLineEdit())
    , m_showsSunburst(new QCheckBox(tr("&Show Sunburst")))
    , m_generate(new QPushButton(tr("&Generate Visualization")))
    , m_map(new TreemapWidget())
    , m_chart(new ChartWidget(ChartFactory::Bar))
    , m_sunburst(new SunburstWidget())
    , m_progress(new ProgressRow())
    , m_files(std::make_shared<std::vector<FoundFile>>()) {
    m_chartType->addItem(tr("Bar"), ChartFactory::Bar);
    m_chartType->addItem(tr("Pie"), ChartFactory::Pie);
    m_chartType->addItem(tr("Line"), ChartFactory::Line);
    auto* chartLabel = new QLabel(tr("&Chart:"));
    chartLabel->setBuddy(m_chartType);
    auto* filterLabel = new QLabel(tr("F&ilter:"));
    filterLabel->setBuddy(m_filter);
    m_map->setMinimumHeight(200);
    m_sunburst->hide();

    auto* controls = new QHBoxLayout();
    controls->addWidget(chartLabel);
    controls->addWidget(m_chartType);
    controls->addWidget(filterLabel);
    controls->addWidget(m_filter, 1);
    controls->addWidget(m_showsSunburst);
    controls->addWidget(m_generate);
    auto* charts = new QHBoxLayout();
    charts->addWidget(m_chart, 1);
    charts->addWidget(m_sunburst, 1);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_folder);
    layout->addLayout(controls);
    layout->addWidget(m_map, 1);
    layout->addLayout(charts, 1);
    layout->addWidget(m_progress);

    connect(m_generate, &QPushButton::clicked, this,
            [this] { m_folder->withFolder([this](const QString& folder) { generate(folder); }); });
    connect(m_showsSunburst, &QCheckBox::toggled, m_sunburst, &QWidget::setVisible);
    connect(m_chartType, &QComboBox::currentIndexChanged, this, &VisualizationTab::updateChart);
    // Each key would prepare a chart that nobody sees, because the next one replaces it
    m_pause.setSingleShot(true);
    m_pause.setInterval(250);
    connect(m_filter, &QLineEdit::textChanged, &m_pause, qOverload<>(&QTimer::start));
    connect(&m_pause, &QTimer::timeout, this, &VisualizationTab::updateChart);
    connect(&services.scan, &ScanService::finished, this, &VisualizationTab::updateMap);
}

void VisualizationTab::generate(const QString& folder) {
    Task* task = m_services.tasks.run(
        this,
        [folder](TaskControl& control) {
            FolderData data;
            data.files = readFolder(folder, control);
            data.sunburst = readSunburst(folder, [&control] { return control.cancelled(); });
            return data;
        },
        [this](FolderData data) {
            const QString count = QLocale().toString(static_cast<qulonglong>(data.files.size()));
            m_progress->end(tr("Files that have been read: %1").arg(count));
            m_files = std::make_shared<std::vector<FoundFile>>(std::move(data.files));
            m_sunburst->setRoot(data.sunburst);
            updateChart();
        });
    followTask(task, m_progress, m_generate, tr("Reading %1").arg(folder));
}

void VisualizationTab::updateChart() {
    if (m_chartTask)
        m_chartTask->cancel();
    const auto type = static_cast<ChartFactory::ChartType>(m_chartType->currentData().toInt());
    m_chartTask = m_services.tasks.run(
        this,
        [files = m_files, filter = m_filter->text().trimmed(), type](TaskControl&) {
            return type == ChartFactory::Line ? sizeByMonth(*files, filter, QDate::currentDate())
                                              : sizeByType(*files, filter);
        },
        [this, type](const ChartData& data) {
            m_chart->setChartType(type);
            m_chart->setChartData(data);
        });
}

void VisualizationTab::updateMap(const ScanSummary& summary) {
    if (m_mapTask)
        m_mapTask->cancel();
    m_mapTask = m_services.tasks.run(
        this,
        [&index = m_services.lastResult.index(), folder = summary.folder](TaskControl&) {
            return mapOf(index, folder);
        },
        [this](std::unique_ptr<TreemapNode> map) { m_map->setTreemap(std::move(map)); });
}

static QString title() { return VisualizationTab::tr("Visualization"); }

static QWidget* create(Services& services, WindowFrame&) { return new VisualizationTab(services); }

static const Registered<TabEntry> registered({"visualization", 30, title, create});
