#include <QCoreApplication>
#include <QLabel>

#include "window/registry.h"

struct SecurityTab {
    Q_DECLARE_TR_FUNCTIONS(SecurityTab)
};

static QString title() { return SecurityTab::tr("Security Scan"); }

static QWidget* create(Services&, WindowFrame&) {
    auto* text = new QLabel(SecurityTab::tr("This version does not read YARA rules yet. See docs/guia/yara.md"));
    text->setAlignment(Qt::AlignCenter);
    return text;
}

static const Registered<TabEntry> registered({"security", 70, title, create});
