#include <QtTest/QTest>
#include <QSignalSpy>
#include <QPushButton>
#include <QProgressBar>
#include <QTextEdit>

#include "modules/frontend/widgets/results_display.h"

using modules::frontend::widgets::ResultsDisplay;

class ResultsDisplayTest : public QObject {
    Q_OBJECT

private slots:
    void initializesWithIdleState();
    void togglesProgressVisibility();
    void appendsMessagesAndClears();
    void emitsCancelSignal();
};

void ResultsDisplayTest::initializesWithIdleState() {
    ResultsDisplay widget;
    auto* progress = widget.findChild<QProgressBar*>();
    auto* cancel = widget.findChild<QPushButton*>();
    auto* text = widget.findChild<QTextEdit*>();

    QVERIFY(progress);
    QVERIFY(cancel);
    QVERIFY(text);

    QVERIFY(progress->isHidden());
    QVERIFY(cancel->isHidden());
    QVERIFY(text->toPlainText().isEmpty());
}

void ResultsDisplayTest::togglesProgressVisibility() {
    ResultsDisplay widget;
    auto* progress = widget.findChild<QProgressBar*>();
    auto* cancel = widget.findChild<QPushButton*>();

    widget.showProgress(true);
    QVERIFY(!progress->isHidden());
    QVERIFY(!cancel->isHidden());

    widget.setProgressRange(10, 20);
    widget.setProgress(15);
    QCOMPARE(progress->minimum(), 10);
    QCOMPARE(progress->maximum(), 20);
    QCOMPARE(progress->value(), 15);

    widget.showProgress(false);
    QVERIFY(progress->isHidden());
    QVERIFY(cancel->isHidden());
}

void ResultsDisplayTest::appendsMessagesAndClears() {
    ResultsDisplay widget;
    auto* text = widget.findChild<QTextEdit*>();

    widget.addMessage("Finished indexing");
    QVERIFY(text->toPlainText().contains("Finished indexing"));

    widget.clear();
    QVERIFY(text->toPlainText().isEmpty());
}

void ResultsDisplayTest::emitsCancelSignal() {
    ResultsDisplay widget;
    widget.showProgress(true);
    auto* cancel = widget.findChild<QPushButton*>();

    QSignalSpy spy(&widget, &ResultsDisplay::cancelRequested);
    QMetaObject::invokeMethod(cancel, "click", Qt::DirectConnection);

    QCOMPARE(spy.count(), 1);
}

QTEST_MAIN(ResultsDisplayTest)
#include "test_results_display.moc"
