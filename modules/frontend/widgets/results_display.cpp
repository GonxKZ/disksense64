#include "modules/frontend/widgets/results_display.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include "libs/utils/utils.h"

namespace modules::frontend::widgets {

ResultsDisplay::ResultsDisplay(QWidget* parent)
    : QWidget(parent)
    , m_textDisplay(nullptr)
    , m_progressBar(nullptr)
    , m_statusLabel(nullptr)
    , m_cancelButton(nullptr) {
    auto* mainLayout = new QVBoxLayout(this);

    m_statusLabel = new QLabel(tr("Ready"));
    mainLayout->addWidget(m_statusLabel);

    m_progressBar = new QProgressBar();
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setVisible(false);
    mainLayout->addWidget(m_progressBar);

    auto* scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);

    // Not a QTextEdit, which would read a name such as "<b>.txt" as HTML
    m_textDisplay = new QPlainTextEdit();
    m_textDisplay->setReadOnly(true);
    m_textDisplay->setLineWrapMode(QPlainTextEdit::NoWrap);

    scrollArea->setWidget(m_textDisplay);
    mainLayout->addWidget(scrollArea, 1);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    m_cancelButton = new QPushButton(tr("Cancel"));
    m_cancelButton->setVisible(false);
    buttonLayout->addWidget(m_cancelButton);
    mainLayout->addLayout(buttonLayout);

    connect(m_cancelButton, &QPushButton::clicked, this, &ResultsDisplay::cancelRequested);
}

ResultsDisplay::~ResultsDisplay() = default;

void ResultsDisplay::addMessage(const QString& message) {
    const QString timestamp = QDateTime::currentDateTime().toString("hh:mm:ss");
    // Each message is one line, also when it has the name of a file with a line break
    const QString line = QString::fromStdString(StringUtils::printable(message.toStdString()));
    m_textDisplay->appendPlainText(QStringLiteral("[%1] %2").arg(timestamp, line));

    if (QScrollBar* scrollbar = m_textDisplay->verticalScrollBar()) {
        scrollbar->setValue(scrollbar->maximum());
    }
}

void ResultsDisplay::clear() { m_textDisplay->clear(); }

void ResultsDisplay::setProgress(int value) { m_progressBar->setValue(value); }

void ResultsDisplay::setProgressRange(int min, int max) { m_progressBar->setRange(min, max); }

void ResultsDisplay::showProgress(bool show) {
    m_progressBar->setVisible(show);
    m_cancelButton->setVisible(show);
    m_statusLabel->setVisible(!show);
}

} // namespace modules::frontend::widgets
