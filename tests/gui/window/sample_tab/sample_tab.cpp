#include <QLabel>

#include "window/registry.h"

static QString title() { return "Sample tab"; }

static QWidget* create(Services&, WindowFrame&) { return new QLabel("The content of the sample"); }

static const Registered<TabEntry> registered({"sample_tab", 25, title, create});
