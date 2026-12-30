#include "dialogs/trash_restore/trash_restore_dialog.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "window/registry.h"

using modules::frontend::printable;

TrashRestoreDialog::TrashRestoreDialog(QWidget* parent)
    : QDialog(parent)
    , m_table(new QTableWidget(0, 3)) {
    setWindowTitle(tr("Restore from Trash"));
    resize(700, 420);
    m_table->setAccessibleName(tr("Files in the trash"));
    m_table->setHorizontalHeaderLabels({tr("Trashed"), tr("Original"), tr("Deleted")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setTabKeyNavigation(false);
    auto* restore = new QPushButton(tr("Restore Selected"));
    restore->setDefault(true);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_table);
    layout->addWidget(restore);
    connect(restore, &QPushButton::clicked, this, &TrashRestoreDialog::restoreSelected);
    loadTrash();
}

void TrashRestoreDialog::loadTrash() {
    m_entries = platform::list_trash();
    m_table->setRowCount(static_cast<int>(m_entries.size()));
    int row = 0;
    for (const platform::TrashEntry& entry : m_entries) {
        m_table->setItem(row, 0, new QTableWidgetItem(printable(entry.trashed_path)));
        m_table->setItem(row, 1, new QTableWidgetItem(printable(entry.original_path)));
        m_table->setItem(row, 2, new QTableWidgetItem(printable(entry.deletion_date)));
        ++row;
    }
}

void TrashRestoreDialog::restoreSelected() {
    const int row = m_table->currentRow();
    if (row < 0)
        return;
    if (platform::restore_from_trash(m_entries[static_cast<size_t>(row)]))
        QMessageBox::information(this, tr("Restore"), tr("Restored to original location."));
    else
        QMessageBox::warning(this, tr("Restore"), tr("Failed to restore."));
    loadTrash();
}

static QString text() { return TrashRestoreDialog::tr("Restore from Trash..."); }

static QString offReason() {
    return TrashRestoreDialog::tr("Off in this version: it overwrites the file that is now in the same place. "
                                  "See docs/guia/limpieza.md");
}

static QDialog* create(Services&, WindowFrame&, QWidget* parent) { return new TrashRestoreDialog(parent); }

static const Registered<DialogEntry> registered({.name = "trash_restore",
                                                 .menu = DialogEntry::Menu::Tools,
                                                 .position = 20,
                                                 .text = text,
                                                 .offReason = offReason,
                                                 .create = create});
