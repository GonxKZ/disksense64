#ifndef SETTINGS_SETTINGS_DIALOG_H
#define SETTINGS_SETTINGS_DIALOG_H

#include <optional>

#include <QDialog>

#include "modules/frontend/widgets/folder_picker.h"
#include "services/preferences.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;

// The preferences that have an effect: the language, where to begin to look for a folder and which files a scan takes
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(Preferences& preferences, QWidget* parent = nullptr);

    // Saves what is written and closes the dialog. If something makes no sense, or cannot be saved, it says what and
    // stays open.
    void accept() override;

private:
    QWidget* createExcludedFolders();
    void fill(const ScanFilters& filters);
    void complain(const QString& problem);
    // Nothing if what is written makes no sense
    std::optional<ScanFilters> chosenFilters();

    Preferences& m_preferences;
    QComboBox* m_language;
    FolderPicker* m_startFolder;
    QListWidget* m_excludedFolders;
    QLineEdit* m_fileTypes;
    QSpinBox* m_minSize;
    QSpinBox* m_maxSize;
    QLabel* m_problem;
};

#endif // SETTINGS_SETTINGS_DIALOG_H
