#include <QCoreApplication>
#include <QMessageBox>

#include "window/registry.h"

struct AboutDialog {
    Q_DECLARE_TR_FUNCTIONS(AboutDialog)
};

static QString text() { return AboutDialog::tr("&About"); }

static QDialog* create(Services&, WindowFrame&, QWidget* parent) {
    const QString page = "https://github.com/GonxKZ/disksense64";
    const QString content = AboutDialog::tr("<h3>DiskSense64 %1</h3>"
                                            "<p>Shows what takes up the space of a disk.</p>"
                                            "<p>Free software under the <a href=\"%2/blob/master/LICENSE\">MIT "
                                            "license</a>.</p>"
                                            "<p><a href=\"%2\">%2</a></p>")
                                .arg(QCoreApplication::applicationVersion(), page);
    auto* dialog =
        new QMessageBox(QMessageBox::NoIcon, AboutDialog::tr("About DiskSense64"), content, QMessageBox::Ok, parent);
    dialog->setTextFormat(Qt::RichText);
    // The links can be reached with the keyboard too
    dialog->setTextInteractionFlags(Qt::TextBrowserInteraction);
    return dialog;
}

static const Registered<DialogEntry>
    registered({.name = "about", .menu = DialogEntry::Menu::Help, .position = 20, .text = text, .create = create});
