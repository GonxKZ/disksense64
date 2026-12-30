#ifndef TRASH_RESTORE_TRASH_RESTORE_DIALOG_H
#define TRASH_RESTORE_TRASH_RESTORE_DIALOG_H

#include <vector>

#include <QDialog>

#include "platform/util/trash.h"

class QTableWidget;

class TrashRestoreDialog : public QDialog {
    Q_OBJECT

public:
    explicit TrashRestoreDialog(QWidget* parent = nullptr);

private:
    void loadTrash();
    void restoreSelected();

    QTableWidget* m_table;
    std::vector<platform::TrashEntry> m_entries;
};

#endif // TRASH_RESTORE_TRASH_RESTORE_DIALOG_H
