#include <QtTest/QTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>

#include "modules/frontend/widgets/visualization_widget.h"

using modules::frontend::widgets::VisualizationWidget;

class VisualizationWidgetTest : public QObject {
    Q_OBJECT

private slots:
    void defaults();
    void switchVisualizationModes();
    void setDataFromFiles();
};

void VisualizationWidgetTest::defaults() {
    VisualizationWidget widget;
    QCOMPARE(widget.currentVisualization(), VisualizationWidget::TwoDTreemap);
    QVERIFY(!widget.isAnimating());
}

void VisualizationWidgetTest::switchVisualizationModes() {
    VisualizationWidget widget;
    widget.setVisualizationType(VisualizationWidget::PieChart);
    QCOMPARE(widget.currentVisualization(), VisualizationWidget::PieChart);

    widget.setVisualizationType(VisualizationWidget::BarChart);
    QCOMPARE(widget.currentVisualization(), VisualizationWidget::BarChart);

    widget.toggleAnimation(true);
    QVERIFY(widget.isAnimating());
    widget.toggleAnimation(false);
    QVERIFY(!widget.isAnimating());
}

void VisualizationWidgetTest::setDataFromFiles() {
    VisualizationWidget widget;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QFile fileA(dir.filePath("a.txt"));
    QVERIFY(fileA.open(QIODevice::WriteOnly));
    fileA.write("hello world");
    fileA.close();

    QFile fileB(dir.filePath("b.log"));
    QVERIFY(fileB.open(QIODevice::WriteOnly));
    fileB.write("123456789");
    fileB.close();

    QDir directory(dir.path());
    QList<QFileInfo> infos = directory.entryInfoList(QDir::Files);
    widget.setData(infos);

    widget.setVisualizationType(VisualizationWidget::BarChart);
    widget.refresh();
    widget.setVisualizationType(VisualizationWidget::LineChart);
    widget.toggleAnimation(true);
    widget.toggleAnimation(false);
}

QTEST_MAIN(VisualizationWidgetTest)
#include "test_visualization_widget.moc"
