#include <QDir>
#include <QTemporaryDir>
#include <QtTest/QTest>

#include "modules/frontend/widgets/sunburst_widget.h"

class SunburstWidgetTest : public QObject {
    Q_OBJECT

private slots:
    void aFolderTakesUpWhatIsInsideIt();
    void itStopsReadingWhenItIsCancelled();
    void itDrawsWhatItHas();
};

static void writeFile(const QString& path, qint64 size) {
    QVERIFY(QDir().mkpath(QFileInfo(path).path()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.resize(size));
}

static bool neverCancelled() { return false; }

void SunburstWidgetTest::aFolderTakesUpWhatIsInsideIt() {
    const QTemporaryDir folder;
    writeFile(folder.filePath("readme.txt"), 5);
    writeFile(folder.filePath("docs/manual.pdf"), 1024);
    writeFile(folder.filePath("docs/old/manual.pdf"), 100);

    const SunburstNode root = readSunburst(folder.path(), neverCancelled);

    QCOMPARE(root.size, 5 + 1024 + 100);
    QCOMPARE(root.children.size(), 2);
    QCOMPARE(root.children[0].name, "docs");
    QCOMPARE(root.children[0].size, 1024 + 100);
}

void SunburstWidgetTest::itStopsReadingWhenItIsCancelled() {
    const QTemporaryDir folder;
    for (int i = 0; i < 100; ++i)
        writeFile(folder.filePath(QString::number(i)), 1);
    int asked = 0;

    const SunburstNode root = readSunburst(folder.path(), [&asked] { return ++asked > 10; });

    QCOMPARE(root.children.size(), 10);
}

void SunburstWidgetTest::itDrawsWhatItHas() {
    SunburstWidget widget;
    widget.resize(320, 240);
    const QImage empty = widget.grab().toImage();

    widget.setRoot({"root", 3, {{"a", 1, {}}, {"docs", 2, {{"b", 2, {}}}}}});
    QVERIFY(widget.grab().toImage() != empty);

    widget.clear();
    QCOMPARE(widget.grab().toImage(), empty);
}

QTEST_MAIN(SunburstWidgetTest)
#include "test_sunburst_widget.moc"
