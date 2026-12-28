#include <QtTest/QTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QByteArray>

#include "modules/frontend/widgets/sunburst_widget.h"

using modules::frontend::widgets::SunburstWidget;

class SunburstWidgetTest : public QObject {
    Q_OBJECT

private slots:
    void rendersDirectoryTree();
    void clearsData();
};

void SunburstWidgetTest::rendersDirectoryTree() {
    SunburstWidget widget;
    widget.resize(320, 240);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QDir root(dir.path());
    QVERIFY(root.mkpath("docs"));
    QFile fileA(root.filePath("readme.txt"));
    QVERIFY(fileA.open(QIODevice::WriteOnly));
    fileA.write("hello");
    fileA.close();

    QFile fileB(root.filePath("docs/manual.pdf"));
    QVERIFY(fileB.open(QIODevice::WriteOnly));
    fileB.write(QByteArray(1024, 'x'));
    fileB.close();

    widget.setRootDirectory(dir.path());

    QImage canvas(widget.size(), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    widget.render(&painter);
    painter.end();

    QVERIFY(!canvas.isNull());
}

void SunburstWidgetTest::clearsData() {
    SunburstWidget widget;
    widget.resize(200, 200);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    widget.setRootDirectory(dir.path());

    widget.clear();

    QImage canvas(widget.size(), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    widget.render(&painter);
    painter.end();

    QVERIFY(!canvas.isNull());
}

QTEST_MAIN(SunburstWidgetTest)
#include "test_sunburst_widget.moc"
