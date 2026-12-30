#include "dialogs/export/export_dialog.h"

#include <QDir>
#include <QLocale>
#include <QMessageBox>

#include "dialogs/export/export_file.h"
#include "services/services.h"
#include "window/registry.h"
#include "window/window_frame.h"

ExportDialog::ExportDialog(Services& services, WindowFrame& window, QWidget* parent)
    : QFileDialog(parent, tr("Export Results"), QDir::homePath(), tr("JSON (*.json);;CSV (*.csv)"))
    , m_services(services)
    , m_window(window) {
    setAcceptMode(QFileDialog::AcceptSave);
    selectFile("disksense_export.json");
    connect(this, &QFileDialog::fileSelected, this, &ExportDialog::write);
}

static void showError(QWidget* parent, const QString& error) {
    auto* message =
        new QMessageBox(QMessageBox::Warning, ExportDialog::tr("Export Results"),
                        ExportDialog::tr("The results could not be exported: %1").arg(error), QMessageBox::Ok, parent);
    message->setTextFormat(Qt::PlainText);
    message->setAttribute(Qt::WA_DeleteOnClose);
    message->open();
}

void ExportDialog::write(const QString& destination) {
    // The dialog is about to be deleted, so the window receives the result
    QWidget* parent = parentWidget();
    Task* task = m_services.tasks.run(
        parent,
        [&index = m_services.lastResult.index(), destination](TaskControl& control) {
            const std::vector<FileEntry> files = index.all();
            exportFiles(files, destination, control);
            return static_cast<quint64>(files.size());
        },
        [&window = m_window, destination](quint64 count) {
            window.showMessage(tr("Files written in %1: %2").arg(destination, QLocale().toString(count)));
        });
    connect(task, &Task::ended, parent, [parent](Task::Outcome outcome, const QString& error) {
        if (outcome == Task::Outcome::Failed)
            showError(parent, error);
    });
}

static QString text() { return ExportDialog::tr("&Export Results..."); }

static QDialog* create(Services& services, WindowFrame& window, QWidget* parent) {
    return new ExportDialog(services, window, parent);
}

static const Registered<DialogEntry> registered({.name = "export",
                                                 .menu = DialogEntry::Menu::File,
                                                 .position = 10,
                                                 .text = text,
                                                 .shortcut = "Ctrl+E",
                                                 .create = create});
