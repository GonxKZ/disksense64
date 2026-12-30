#ifndef RESIDUE_RESIDUE_TAB_H
#define RESIDUE_RESIDUE_TAB_H

#include <QWidget>

#include "core/cleanup/cleanup.h"
#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/results_display.h"

class QCheckBox;
class QLineEdit;
class QPushButton;
class QSpinBox;
struct Services;

// Looks for what other programs have left behind. It changes nothing.
class ResidueTab : public QWidget {
    Q_OBJECT

public:
    explicit ResidueTab(Services& services);

private:
    void analyze(const QString& folder);
    CleanupOptions chosenOptions() const;

    Services& m_services;
    FolderPicker* m_folder;
    QLineEdit* m_extensions;
    QSpinBox* m_days;
    QCheckBox* m_emptyFolders;
    QPushButton* m_analyze;
    ResultsDisplay* m_results;
};

#endif // RESIDUE_RESIDUE_TAB_H
