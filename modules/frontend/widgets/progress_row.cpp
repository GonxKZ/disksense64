#include "modules/frontend/widgets/progress_row.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>

#include "modules/frontend/text.h"

namespace modules::frontend::widgets {

ProgressRow::ProgressRow(QWidget* parent)
    : QWidget(parent)
    , m_text(new QLabel())
    , m_bar(new QProgressBar())
    , m_cancel(new QPushButton(tr("Cancel"))) {
    // Not as HTML, because it may have the name of a file. It may also be long, and the window has to be able to shrink
    m_text->setTextFormat(Qt::PlainText);
    m_text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_bar->setAccessibleName(tr("Progress"));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_text, 2);
    layout->addWidget(m_bar, 1);
    layout->addWidget(m_cancel);

    connect(m_cancel, &QPushButton::clicked, this, &ProgressRow::cancelRequested);
    end(tr("Ready"));
}

void ProgressRow::begin(const QString& text) {
    setText(text);
    setProgress(0, 0);
    setActive(true);
}

void ProgressRow::setText(const QString& text) { m_text->setText(printable(text)); }

void ProgressRow::setProgress(qint64 done, qint64 total) {
    // The bar counts with 32 bits, and a disk has more bytes than that
    m_bar->setRange(0, total > 0 ? 1000 : 0);
    m_bar->setValue(total > 0 ? static_cast<int>(1000.0 * static_cast<double>(done) / static_cast<double>(total)) : 0);
}

void ProgressRow::end(const QString& text) {
    setText(text);
    setActive(false);
}

void ProgressRow::setActive(bool active) {
    m_active = active;
    m_bar->setVisible(active);
    m_cancel->setVisible(active);
}

} // namespace modules::frontend::widgets
