#include "modules/frontend/widgets/results_display.h"

#include <QPlainTextEdit>
#include <QTime>
#include <QVBoxLayout>

#include "modules/frontend/text.h"
#include "modules/frontend/widgets/progress_row.h"

namespace modules::frontend::widgets {

ResultsDisplay::ResultsDisplay(QWidget* parent)
    : QWidget(parent)
    , m_progress(new ProgressRow())
    // Not a QTextEdit, which would read a name such as "<b>.txt" as HTML
    , m_messages(new QPlainTextEdit()) {
    m_messages->setAccessibleName(tr("Results"));
    m_messages->setReadOnly(true);
    m_messages->setLineWrapMode(QPlainTextEdit::NoWrap);
    // Nobody reads more, and they take up memory for as long as the window is open
    m_messages->setMaximumBlockCount(10000);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_progress);
    layout->addWidget(m_messages, 1);
}

void ResultsDisplay::addMessage(const QString& message) { addMessages({message}); }

void ResultsDisplay::addMessages(const QStringList& messages) {
    if (messages.isEmpty())
        return;
    const QString time = QTime::currentTime().toString("[hh:mm:ss] ");
    QStringList lines;
    for (const QString& message : messages)
        lines << time + printable(message);
    m_messages->appendPlainText(lines.join('\n'));
}

void ResultsDisplay::clear() { m_messages->clear(); }

} // namespace modules::frontend::widgets
