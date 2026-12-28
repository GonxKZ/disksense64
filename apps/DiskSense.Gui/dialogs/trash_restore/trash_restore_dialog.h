#ifndef TRASH_RESTORE_TRASH_RESTORE_DIALOG_H
#define TRASH_RESTORE_TRASH_RESTORE_DIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <vector>
#include "platform/util/trash.h"

class TrashRestoreDialog : public QDialog {
    Q_OBJECT
public:
    explicit TrashRestoreDialog(QWidget* parent=nullptr);

private slots:
    void onRestore();

private:
    void loadTrash();
    QTableWidget* m_table;
    QPushButton* m_restoreBtn;
    std::vector<platform::TrashEntry> m_entries;
};

#endif // TRASH_RESTORE_TRASH_RESTORE_DIALOG_H

