#ifndef VISUALIZATION_VISUALIZATION_TAB_H
#define VISUALIZATION_VISUALIZATION_TAB_H

#include <memory>
#include <vector>

#include <QPointer>
#include <QTimer>
#include <QWidget>

#include "modules/frontend/widgets/chart_widget.h"
#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/progress_row.h"
#include "modules/frontend/widgets/sunburst_widget.h"
#include "modules/frontend/widgets/treemap_widget.h"
#include "services/background_tasks.h"
#include "tabs/visualization/folder_charts.h"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;
struct ScanSummary;
struct Services;

// Draws what takes up the space: the last folder that has been scanned as a map, and the one that is chosen here as
// charts
class VisualizationTab : public QWidget {
    Q_OBJECT

public:
    explicit VisualizationTab(Services& services);

private:
    void generate(const QString& folder);
    void updateChart();
    void updateMap(const ScanSummary& summary);

    Services& m_services;
    FolderPicker* m_folder;
    QComboBox* m_chartType;
    QLineEdit* m_filter;
    QCheckBox* m_showsSunburst;
    QPushButton* m_generate;
    TreemapWidget* m_map;
    ChartWidget* m_chart;
    SunburstWidget* m_sunburst;
    ProgressRow* m_progress;

    // The files of the last folder that has been read. A chart that is being prepared keeps them until it ends
    std::shared_ptr<const std::vector<FoundFile>> m_files;
    QTimer m_pause;
    QPointer<Task> m_chartTask;
    QPointer<Task> m_mapTask;
};

#endif // VISUALIZATION_VISUALIZATION_TAB_H
