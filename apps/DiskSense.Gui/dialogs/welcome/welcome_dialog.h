#ifndef WELCOME_WELCOME_DIALOG_H
#define WELCOME_WELCOME_DIALOG_H

#include <QDialog>

#include "modules/frontend/widgets/folder_picker.h"

class Preferences;
class QCheckBox;

// The first thing that a new person sees. It offers to scan a folder.
class WelcomeDialog : public QDialog {
    Q_OBJECT

public:
    explicit WelcomeDialog(Preferences& preferences, QWidget* parent = nullptr);

signals:
    void startScanRequested(const QString& folder);

private:
    void start(const QString& folder);

    Preferences& m_preferences;
    FolderPicker* m_folder;
    QCheckBox* m_showsAgain;
};

#endif // WELCOME_WELCOME_DIALOG_H
