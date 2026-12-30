#include <QCoreApplication>
#include <QLabel>

#include "window/registry.h"

struct AutomationTab {
    Q_DECLARE_TR_FUNCTIONS(AutomationTab)
};

static QString title() { return AutomationTab::tr("Automation"); }

static QWidget* create(Services&, WindowFrame&) {
    auto* text = new QLabel(
        AutomationTab::tr("This version does not repeat scans by itself yet. See docs/guia/herramientas.md"));
    text->setAlignment(Qt::AlignCenter);
    return text;
}

static const Registered<TabEntry> registered({"automation", 90, title, create});
