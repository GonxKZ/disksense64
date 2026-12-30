#ifndef MODULES_FRONTEND_WIDGETS_FOLDER_PICKER_H
#define MODULES_FRONTEND_WIDGETS_FOLDER_PICKER_H

#include <functional>

#include <QString>
#include <QWidget>

class QLineEdit;

namespace modules::frontend::widgets {

using UseFolder = std::function<void(const QString& folder)>;

// Asks for a folder, beginning at start, and gives it to use(). If the person gives up, it does nothing. The window
// goes on working while the dialog is open.
void askForFolder(QWidget* parent, const QString& start, const UseFolder& use);

/**
 * A folder that is written by hand or chosen in a dialog.
 */
class FolderPicker : public QWidget {
    Q_OBJECT

public:
    // The dialog begins at start while there is no folder written
    explicit FolderPicker(const QString& start, QWidget* parent = nullptr);

    QString folder() const;
    void setFolder(const QString& folder);

    // Gives the folder to use(). If there is none, it asks for it first
    void withFolder(const UseFolder& use);

signals:
    void folderChanged(const QString& folder);

private:
    void ask(const UseFolder& use);

    const QString m_start;
    QLineEdit* m_edit;
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::askForFolder;
using modules::frontend::widgets::FolderPicker;

#endif // MODULES_FRONTEND_WIDGETS_FOLDER_PICKER_H
