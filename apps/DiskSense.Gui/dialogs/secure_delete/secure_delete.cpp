#include <QCoreApplication>

#include "window/registry.h"

struct SecureDelete {
    Q_DECLARE_TR_FUNCTIONS(SecureDelete)
};

static QString text() { return SecureDelete::tr("Secure Delete File..."); }

static QString offReason() {
    return SecureDelete::tr("Off in this version: if the file is a link, it empties the one that the link leads to. "
                            "See docs/guia/limpieza.md");
}

static const Registered<DialogEntry> registered(
    {.name = "secure_delete", .menu = DialogEntry::Menu::Tools, .position = 10, .text = text, .offReason = offReason});
