#include <QPlainTextEdit>
#include <QtTest/QTest>

#include "modules/frontend/widgets/progress_row.h"
#include "modules/frontend/widgets/results_display.h"

class ResultsDisplayTest : public QObject {
    Q_OBJECT

private slots:
    void beginsEmpty();
    void showsTheMessagesInOrderUntilItIsCleared();
    void showsTheNamesOfTheFilesAsTheyAre();
    void forgetsTheOldestLines();
};

static QStringList linesOf(const ResultsDisplay& display) {
    return display.findChild<QPlainTextEdit*>()->toPlainText().split('\n');
}

void ResultsDisplayTest::beginsEmpty() {
    const ResultsDisplay display;

    QCOMPARE(linesOf(display), QStringList{""});
    QVERIFY(!display.progress()->isActive());
}

void ResultsDisplayTest::showsTheMessagesInOrderUntilItIsCleared() {
    ResultsDisplay display;

    display.addMessage("first");
    display.addMessages({"second", "third"});
    display.addMessages({});

    const QStringList lines = linesOf(display);
    QCOMPARE(lines.size(), 3);
    QVERIFY(lines[0].endsWith("] first"));
    QVERIFY(lines[1].endsWith("] second"));
    QVERIFY(lines[2].endsWith("] third"));

    display.clear();
    QCOMPARE(linesOf(display), QStringList{""});
}

void ResultsDisplayTest::showsTheNamesOfTheFilesAsTheyAre() {
    ResultsDisplay display;

    display.addMessage("[FILE] <h1>factura.tmp (3)");
    display.addMessage("[FILE] c\n[FILE] made-up.tmp (3)");

    const QStringList lines = linesOf(display);
    QCOMPARE(lines.size(), 2);
    QVERIFY(lines[0].endsWith("[FILE] <h1>factura.tmp (3)"));
    QVERIFY(lines[1].endsWith("[FILE] c?[FILE] made-up.tmp (3)"));
}

void ResultsDisplayTest::forgetsTheOldestLines() {
    ResultsDisplay display;
    QStringList messages;
    for (int i = 0; i < 25000; ++i)
        messages << QString::number(i);

    display.addMessages(messages);

    const QStringList lines = linesOf(display);
    QCOMPARE(lines.size(), 10000);
    QVERIFY(lines.last().endsWith("] 24999"));
}

QTEST_MAIN(ResultsDisplayTest)
#include "test_results_display.moc"
