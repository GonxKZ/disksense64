#include "modules/frontend/widgets/results_display.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextEdit>
#include <QVBoxLayout>

namespace modules::frontend::widgets {

ResultsDisplay::ResultsDisplay(QWidget* parent)
    : QWidget(parent)
    , m_textDisplay(nullptr)
    , m_progressBar(nullptr)
    , m_statusLabel(nullptr)
    , m_cancelButton(nullptr)
{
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

    m_textDisplay = new QTextEdit();
    m_textDisplay->setReadOnly(true);
    m_textDisplay->setLineWrapMode(QTextEdit::NoWrap);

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
    const QString formattedMessage = QStringLiteral("[%1] %2").arg(timestamp, message);
    m_textDisplay->append(formattedMessage);

    if (QScrollBar* scrollbar = m_textDisplay->verticalScrollBar()) {
        scrollbar->setValue(scrollbar->maximum());
    }
}

void ResultsDisplay::clear() {
    m_textDisplay->clear();
}

void ResultsDisplay::setProgress(int value) {
    m_progressBar->setValue(value);
}

void ResultsDisplay::setProgressRange(int min, int max) {
    m_progressBar->setRange(min, max);
}

void ResultsDisplay::showProgress(bool show) {
    m_progressBar->setVisible(show);
    m_cancelButton->setVisible(show);
    m_statusLabel->setVisible(!show);
}

} // namespace modules::frontend::widgets
