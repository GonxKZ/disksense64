#include <QDialog>

#include "window/registry.h"

static QString text() { return "Sample dialog"; }

static QDialog* create(Services&, WindowFrame&, QWidget* parent) {
    auto* dialog = new QDialog(parent);
    dialog->setWindowTitle("Sample dialog");
    return dialog;
}

static const Registered<DialogEntry> registered({.name = "sample_dialog",
                                                 .menu = DialogEntry::Menu::Help,
                                                 .position = 15,
                                                 .text = text,
                                                 .shortcut = "Ctrl+F1",
                                                 .create = create});
