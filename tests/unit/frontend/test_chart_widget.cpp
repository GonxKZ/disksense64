#include <QtTest/QTest>
#include <QSignalSpy>

#include "modules/frontend/widgets/chart_widget.h"

using modules::frontend::widgets::ChartWidget;

class ChartWidgetTest : public QObject {
    Q_OBJECT

private slots:
    void clickingABarSaysWhichOne();
    void clickingOutsideTheBarsSaysNothing();
};

static ChartData twoEqualBars() {
    ChartData data;
    data.addDataPoint("Images", 10.0);
    data.addDataPoint("Videos", 10.0);
    return data;
}

void ChartWidgetTest::clickingABarSaysWhichOne() {
    ChartWidget widget(ChartFactory::Bar);
    widget.setChartData(twoEqualBars());
    widget.resize(400, 300);
    widget.grab(); // the bars get their place when the widget is painted

    QSignalSpy selected(&widget, &ChartWidget::dataPointSelected);
    QTest::mouseClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(100, 250));
    QTest::mouseClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(300, 250));

    QCOMPARE(selected.count(), 2);
    QCOMPARE(selected.at(0).at(0).toInt(), 0);
    QCOMPARE(selected.at(1).at(0).toInt(), 1);
}

void ChartWidgetTest::clickingOutsideTheBarsSaysNothing() {
    ChartWidget widget(ChartFactory::Bar);
    widget.setChartData(twoEqualBars());
    widget.resize(400, 300);
    widget.grab();

    QSignalSpy selected(&widget, &ChartWidget::dataPointSelected);
    QTest::mouseClick(&widget, Qt::LeftButton, Qt::NoModifier, QPoint(100, 15));

    QCOMPARE(selected.count(), 0);
}

QTEST_MAIN(ChartWidgetTest)
#include "test_chart_widget.moc"
