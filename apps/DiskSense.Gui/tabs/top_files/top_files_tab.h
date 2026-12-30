#ifndef TOP_FILES_TOP_FILES_TAB_H
#define TOP_FILES_TOP_FILES_TAB_H

#include <QWidget>

#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/progress_row.h"

class QPushButton;
class QTableWidget;
struct Services;

// The largest files of a folder
class TopFilesTab : public QWidget {
    Q_OBJECT

public:
    explicit TopFilesTab(Services& services);

private:
    void analyze(const QString& folder);

    Services& m_services;
    FolderPicker* m_folder;
    QPushButton* m_analyze;
    QTableWidget* m_files;
    ProgressRow* m_progress;
};

#endif // TOP_FILES_TOP_FILES_TAB_H
