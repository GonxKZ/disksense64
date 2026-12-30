#include <QCoreApplication>
#include <QLabel>

#include "window/registry.h"

struct SimilarityTab {
    Q_DECLARE_TR_FUNCTIONS(SimilarityTab)
};

static QString title() { return SimilarityTab::tr("Similarity Detection"); }

static QWidget* create(Services&, WindowFrame&) {
    auto* text = new QLabel(
        SimilarityTab::tr("This version does not look for similar files yet. See docs/guia/imagenes-parecidas.md"));
    text->setAlignment(Qt::AlignCenter);
    return text;
}

static const Registered<TabEntry> registered({"similarity", 50, title, create});
