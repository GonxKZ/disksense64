#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest/QTest>

#include "modules/frontend/widgets/progress_row.h"

class ProgressRowTest : public QObject {
    Q_OBJECT

private slots:
    void theBarAndTheButtonAreOnlyThereWhileTheWorkLasts();
    void theBarFillsUpEvenWithMoreThanWhatFitsIn32Bits();
    void theButtonAsksToCancel();
    void aNameIsReadAsItIsAndDoesNotWidenTheWindow();
};

void ProgressRowTest::theBarAndTheButtonAreOnlyThereWhileTheWorkLasts() {
    ProgressRow row;
    const auto* bar = row.findChild<QProgressBar*>();
    const auto* cancel = row.findChild<QPushButton*>();
    QVERIFY(bar->isHidden());
    QVERIFY(cancel->isHidden());

    row.begin("Reading");
    QVERIFY(row.isActive());
    QVERIFY(!bar->isHidden());
    QVERIFY(!cancel->isHidden());

    row.end("Finished");
    QVERIFY(!row.isActive());
    QVERIFY(bar->isHidden());
    QVERIFY(cancel->isHidden());
    QCOMPARE(row.findChild<QLabel*>()->text(), "Finished");
}

void ProgressRowTest::theBarFillsUpEvenWithMoreThanWhatFitsIn32Bits() {
    ProgressRow row;
    const auto* bar = row.findChild<QProgressBar*>();

    row.begin("Reading");
    QCOMPARE(bar->maximum(), 0); // Nobody knows how much there is, so it only moves

    row.setProgress(6'000'000'000, 8'000'000'000);
    QCOMPARE(bar->value(), bar->maximum() * 3 / 4);

    row.begin("Reading another");
    QCOMPARE(bar->maximum(), 0);
}

void ProgressRowTest::theButtonAsksToCancel() {
    ProgressRow row;
    row.begin("Reading");
    const QSignalSpy requests(&row, &ProgressRow::cancelRequested);

    row.findChild<QPushButton*>()->click();

    QCOMPARE(requests.count(), 1);
}

void ProgressRowTest::aNameIsReadAsItIsAndDoesNotWidenTheWindow() {
    ProgressRow row;
    row.begin("Reading");
    const int before = row.minimumSizeHint().width();

    row.setText("<b>a</b>\n" + QString(5000, 'a'));

    QVERIFY(row.findChild<QLabel*>()->text().startsWith("<b>a</b>?a"));
    QCOMPARE(row.findChild<QLabel*>()->textFormat(), Qt::PlainText);
    QCOMPARE(row.minimumSizeHint().width(), before);
}

QTEST_MAIN(ProgressRowTest)
#include "test_progress_row.moc"
