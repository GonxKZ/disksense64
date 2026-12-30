#include <QtTest/QTest>
#include <QImage>
#include <QPainter>
#include <QTextDocumentFragment>
#include <QToolTip>

#include "modules/frontend/widgets/treemap_widget.h"

using modules::frontend::widgets::TreemapWidget;

namespace {

std::unique_ptr<TreemapNode> makeSampleTreemap() {
    auto root = std::make_unique<TreemapNode>();
    root->name = "root";
    root->isDirectory = true;
    root->totalSize = 300;
    root->bounds = Rect(0, 0, 300, 200);
    root->fileEntry.fullPath = "/root";

    auto childFile = std::make_unique<TreemapNode>();
    childFile->name = "file.txt";
    childFile->isDirectory = false;
    childFile->totalSize = 100;
    childFile->bounds = Rect(0, 0, 100, 200);
    childFile->fileEntry.fullPath = "/root/file.txt";

    auto childDir = std::make_unique<TreemapNode>();
    childDir->name = "dir";
    childDir->isDirectory = true;
    childDir->totalSize = 200;
    childDir->bounds = Rect(100, 0, 200, 200);
    childDir->fileEntry.fullPath = "/root/dir";

    auto nestedFile = std::make_unique<TreemapNode>();
    nestedFile->name = "nested.bin";
    nestedFile->isDirectory = false;
    nestedFile->totalSize = 200;
    nestedFile->bounds = Rect(100, 0, 200, 200);
    nestedFile->fileEntry.fullPath = "/root/dir/nested.bin";

    childDir->children.push_back(std::move(nestedFile));
    root->children.push_back(std::move(childFile));
    root->children.push_back(std::move(childDir));

    return root;
}

} // namespace

class TreemapWidgetTest : public QObject {
    Q_OBJECT

private slots:
    void initializesWithMouseTracking();
    void setsAndClearsTreemap();
    void rendersTreemapWithoutCrashing();
    void showsTheNameOfTheFileAsItIs();
};

void TreemapWidgetTest::initializesWithMouseTracking() {
    TreemapWidget widget;
    QVERIFY(widget.hasMouseTracking());
    QVERIFY(!widget.hasTreemap());
    QCOMPARE(widget.nodeCount(), 0);
}

void TreemapWidgetTest::setsAndClearsTreemap() {
    TreemapWidget widget;
    widget.setTreemap(makeSampleTreemap());

    QVERIFY(widget.hasTreemap());
    QCOMPARE(widget.nodeCount(), 4); // root + 3 descendants

    widget.clear();
    QVERIFY(!widget.hasTreemap());
    QCOMPARE(widget.nodeCount(), 0);
}

void TreemapWidgetTest::rendersTreemapWithoutCrashing() {
    TreemapWidget widget;
    widget.resize(320, 200);
    widget.setTreemap(makeSampleTreemap());

    QImage canvas(widget.size(), QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    QPainter painter(&canvas);
    widget.render(&painter);
    painter.end();

    QVERIFY(widget.hasTreemap());
    QCOMPARE(widget.nodeCount(), 4);
}

void TreemapWidgetTest::showsTheNameOfTheFileAsItIs() {
    auto root = std::make_unique<TreemapNode>();
    root->name = "<b>a</b>\nSize: 5.00 TB";
    root->totalSize = 3;
    TreemapWidget widget;
    widget.resize(320, 200);
    widget.setTreemap(std::move(root));
    widget.show();
    QVERIFY(QTest::qWaitForWindowExposed(&widget));

    QTest::mouseClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(10, 10));

    const QString whatIsRead = QTextDocumentFragment::fromHtml(QToolTip::text()).toPlainText();
    QVERIFY(whatIsRead.startsWith("Name: <b>a</b>?Size: 5.00 TB\nSize: 3 bytes\n"));
}

QTEST_MAIN(TreemapWidgetTest)
#include "test_treemap_widget.moc"
