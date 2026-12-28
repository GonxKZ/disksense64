#ifndef MODULES_FRONTEND_WIDGETS_CHART_WIDGET_H
#define MODULES_FRONTEND_WIDGETS_CHART_WIDGET_H

#include <QWidget>

#include <memory>

#include "core/gfx/charts.h"

namespace modules::frontend::widgets {

class ChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit ChartWidget(ChartFactory::ChartType chartType, QWidget* parent = nullptr);
    ~ChartWidget() override;

    void setChartData(const ChartData& data);
    void clear();

    void setChartType(ChartFactory::ChartType type);
    ChartFactory::ChartType chartType() const;

signals:
    void dataPointSelected(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void renderChart(QPainter* painter);
    void updateChart();

    std::unique_ptr<Chart> m_chart;
    ChartFactory::ChartType m_chartType;
    int m_hoveredIndex;
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::ChartWidget;

#endif // MODULES_FRONTEND_WIDGETS_CHART_WIDGET_H
