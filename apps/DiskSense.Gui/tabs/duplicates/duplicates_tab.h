#ifndef DUPLICATES_DUPLICATES_TAB_H
#define DUPLICATES_DUPLICATES_TAB_H

#include <QPointer>
#include <QWidget>

#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/results_display.h"
#include "services/background_tasks.h"

class QPushButton;
class QSpinBox;
class WatchBox;
class WindowFrame;
struct ScanRequest;
struct ScanSummary;
struct Services;

// Scans a folder and looks for the files that are repeated. It also shows the scans that are asked for in the menu or
// in another part of the window that does not show them itself.
class DuplicatesTab : public QWidget {
    Q_OBJECT

public:
    DuplicatesTab(Services& services, WindowFrame& window);

private:
    void showStart(const ScanRequest& request);
    void showProgress(quint64 files, quint64 bytes);
    void showEnd(const ScanSummary& summary);
    void findDuplicates();

    Services& m_services;
    WindowFrame& m_window;
    FolderPicker* m_folder;
    QSpinBox* m_minSize;
    WatchBox* m_watch;
    QPushButton* m_scan;
    QPushButton* m_find;
    ResultsDisplay* m_results;
    QPointer<Task> m_search;
    bool m_showsScan = false; // Whether the scan in progress is one of those that this tab shows
};

#endif // DUPLICATES_DUPLICATES_TAB_H
