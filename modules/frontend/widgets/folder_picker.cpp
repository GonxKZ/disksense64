#include "modules/frontend/widgets/folder_picker.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace modules::frontend::widgets {

void askForFolder(QWidget* parent, const QString& start, const UseFolder& use) {
    auto* dialog = new QFileDialog(parent, FolderPicker::tr("Select a directory"), start);
    dialog->setFileMode(QFileDialog::Directory);
    dialog->setOption(QFileDialog::ShowDirsOnly);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    QObject::connect(dialog, &QFileDialog::fileSelected, parent, use);
    dialog->open();
}

FolderPicker::FolderPicker(const QString& start, QWidget* parent)
    : QWidget(parent)
    , m_start(start)
    , m_edit(new QLineEdit()) {
    auto* label = new QLabel(tr("&Directory:"));
    label->setBuddy(m_edit);
    auto* browse = new QPushButton(tr("Browse..."));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(label);
    layout->addWidget(m_edit, 1);
    layout->addWidget(browse);

    connect(m_edit, &QLineEdit::textChanged, this, [this] { emit folderChanged(folder()); });
    connect(browse, &QPushButton::clicked, this, [this] { ask([](const QString&) {}); });
}

QString FolderPicker::folder() const {
    const QString text = m_edit->text();
    const QString trimmed = text.trimmed();
    // The spaces at the ends usually come from copying the path, but the name of a folder can end in one
    return text != trimmed && QDir(text).exists() ? text : trimmed;
}

void FolderPicker::setFolder(const QString& folder) { m_edit->setText(folder); }

void FolderPicker::withFolder(const UseFolder& use) {
    if (folder().isEmpty())
        ask(use);
    else
        use(folder());
}

void FolderPicker::ask(const UseFolder& use) {
    askForFolder(this, folder().isEmpty() ? m_start : folder(), [this, use](const QString& chosen) {
        setFolder(chosen);
        use(chosen);
    });
}

} // namespace modules::frontend::widgets
