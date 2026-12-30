#ifndef DASHBOARD_DASHBOARD_TAB_H
#define DASHBOARD_DASHBOARD_TAB_H

#include <QWidget>

class QGroupBox;
class QLabel;
class QTableWidget;
class WindowFrame;
struct ScanSummary;
struct Services;

// What there is in this computer and what the scans of this run have found. It makes no figure up: without a scan,
// it says that there is none.
class DashboardTab : public QWidget {
    Q_OBJECT

public:
    DashboardTab(Services& services, WindowFrame& window);

private:
    QGroupBox* createSystemInfo();
    QGroupBox* createLastScan();
    QGroupBox* createRecentScans();
    QGroupBox* createQuickAccess();

    void updateSystemInfo();
    void addScan(const ScanSummary& summary);

    Services& m_services;
    WindowFrame& m_window;
    QLabel* m_memory = nullptr;
    QLabel* m_disk = nullptr;
    QLabel* m_updated = nullptr;
    QLabel* m_lastScan = nullptr;
    QTableWidget* m_scans = nullptr;
};

#endif // DASHBOARD_DASHBOARD_TAB_H
