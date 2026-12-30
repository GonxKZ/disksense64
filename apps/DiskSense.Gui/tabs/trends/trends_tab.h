#ifndef TRENDS_TRENDS_TAB_H
#define TRENDS_TRENDS_TAB_H

#include <filesystem>

#include <QWidget>

#include "modules/frontend/widgets/chart_widget.h"

class QLabel;
struct ScanSummary;
struct Services;

// How much the last folder that has been scanned took up in each of its scans
class TrendsTab : public QWidget {
    Q_OBJECT

public:
    explicit TrendsTab(Services& services);

private:
    void addScan(const ScanSummary& summary);
    void refresh();

    Services& m_services;
    const std::filesystem::path m_file;
    QLabel* m_folder;
    ChartWidget* m_chart;
};

#endif // TRENDS_TRENDS_TAB_H
