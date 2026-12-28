#include <QtTest/QTest>
#include <QSignalSpy>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QProgressBar>

#include "modules/frontend/widgets/results_display.h"

using modules::frontend::widgets::ResultsDisplay;

class ResultsDisplayTest : public QObject {
    Q_OBJECT

private slots:
    void initializesWithIdleState();
    void togglesProgressVisibility();
    void appendsMessagesAndClears();
    void showsTheNamesOfTheFilesAsTheyAre();
    void emitsCancelSignal();
};

void ResultsDisplayTest::initializesWithIdleState() {
    ResultsDisplay widget;
    auto* progress = widget.findChild<QProgressBar*>();
    auto* cancel = widget.findChild<QPushButton*>();
    auto* text = widget.findChild<QPlainTextEdit*>();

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
    auto* text = widget.findChild<QPlainTextEdit*>();

    widget.addMessage("Finished indexing");
    QVERIFY(text->toPlainText().contains("Finished indexing"));

    widget.clear();
    QVERIFY(text->toPlainText().isEmpty());
}

void ResultsDisplayTest::showsTheNamesOfTheFilesAsTheyAre() {
    ResultsDisplay widget;
    auto* text = widget.findChild<QPlainTextEdit*>();

    widget.addMessage("[FILE] <b>a</b><!--.tmp (3)");
    widget.addMessage("[FILE] c\n[FILE] made-up.tmp (3)");

    const QStringList lines = text->toPlainText().split('\n');
    QCOMPARE(lines.size(), 2);
    QVERIFY(lines[0].endsWith("[FILE] <b>a</b><!--.tmp (3)"));
    QVERIFY(lines[1].endsWith("[FILE] c?[FILE] made-up.tmp (3)"));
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
