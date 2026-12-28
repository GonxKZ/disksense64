#include "modules/frontend/widgets/chart_widget.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace modules::frontend::widgets {

ChartWidget::ChartWidget(ChartFactory::ChartType chartType, QWidget* parent)
    : QWidget(parent)
    , m_chart(ChartFactory::createChart(chartType, this))
    , m_chartType(chartType)
    , m_hoveredIndex(-1) {
    setMinimumSize(400, 300);
}

ChartWidget::~ChartWidget() = default;

void ChartWidget::setChartData(const ChartData& data) {
    if (m_chart) {
        m_chart->setData(data);
        update();
    }
}

void ChartWidget::clear() {
    if (m_chart) {
        ChartData emptyData;
        m_chart->setData(emptyData);
        update();
    }
}

void ChartWidget::setChartType(ChartFactory::ChartType type) {
    if (m_chartType != type) {
        m_chartType = type;
        m_chart = ChartFactory::createChart(type, this);
        update();
    }
}

ChartFactory::ChartType ChartWidget::chartType() const { return m_chartType; }

void ChartWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (m_chart) {
        renderChart(&painter);
    } else {
        painter.fillRect(rect(), Qt::lightGray);
        painter.setPen(Qt::darkGray);
        painter.drawText(rect(), Qt::AlignCenter,
                         QStringLiteral("%1 Chart\n(Data would appear here)")
                             .arg(m_chartType == ChartFactory::Pie   ? QStringLiteral("Pie")
                                  : m_chartType == ChartFactory::Bar ? QStringLiteral("Bar")
                                                                     : QStringLiteral("Line")));
    }
}

void ChartWidget::mousePressEvent(QMouseEvent* event) {
    if (m_chart && event->button() == Qt::LeftButton) {
        int dataIndex;
        if (m_chart->hitTest(event->pos(), dataIndex)) {
            emit dataPointSelected(dataIndex);
        }
    }
    QWidget::mousePressEvent(event);
}

void ChartWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_chart) {
        int dataIndex;
        if (m_chart->hitTest(event->pos(), dataIndex)) {
            if (dataIndex != m_hoveredIndex) {
                m_hoveredIndex = dataIndex;
                update();
            }
        } else if (m_hoveredIndex != -1) {
            m_hoveredIndex = -1;
            update();
        }
    }
    QWidget::mouseMoveEvent(event);
}

void ChartWidget::leaveEvent(QEvent* event) {
    if (m_hoveredIndex != -1) {
        m_hoveredIndex = -1;
        update();
    }
    QWidget::leaveEvent(event);
}

void ChartWidget::renderChart(QPainter* painter) {
    QRectF bounds = rect().adjusted(10, 10, -10, -10);
    if (m_chart) {
        m_chart->setBounds(bounds);
        m_chart->render();
    }

    painter->fillRect(bounds, Qt::white);
    painter->setPen(QPen(Qt::black, 1));
    painter->drawRect(bounds);

    if (!m_chart) {
        painter->drawText(bounds, Qt::AlignCenter, tr("No chart"));
        return;
    }

    const ChartData& data = m_chart->data();
    if (data.count() == 0) {
        painter->drawText(bounds, Qt::AlignCenter, tr("No data"));
        return;
    }

    if (m_chartType == ChartFactory::Pie) {
        double total = data.totalValue();
        QRectF pieRect = bounds.adjusted(10, 10, -10, -10);
        double startAngle = 0.0;
        for (int i = 0; i < data.count(); ++i) {
            const auto& dp = data.dataPoints().at(i);
            double span = (dp.value / total) * 360.0;
            QColor color = dp.color.isValid() ? dp.color : QColor::fromHsv((i * 360) / data.count(), 200, 220);
            painter->setBrush(color);
            painter->drawPie(pieRect, int(startAngle * 16), int(span * 16));
            startAngle += span;
        }
    } else if (m_chartType == ChartFactory::Bar) {
        double maxVal = 0.0;
        for (const auto& dp : data.dataPoints()) {
            maxVal = qMax(maxVal, dp.value);
        }
        if (maxVal <= 0) {
            maxVal = 1.0;
        }
        const double spacing = 6.0;
        double barWidth = (bounds.width() - spacing * (data.count() + 1)) / data.count();
        double x = bounds.left() + spacing;
        for (int i = 0; i < data.count(); ++i) {
            const auto& dp = data.dataPoints().at(i);
            double h = (dp.value / maxVal) * (bounds.height() - 30);
            QRectF bar(x, bounds.bottom() - h, barWidth, h);
            QColor color = dp.color.isValid() ? dp.color : QColor::fromHsv((i * 360) / data.count(), 200, 220);
            painter->fillRect(bar, color);
            painter->drawRect(bar);
            x += barWidth + spacing;
        }
    } else {
        double maxVal = 0.0;
        double minVal = 0.0;
        for (int i = 0; i < data.count(); ++i) {
            double v = data.dataPoints().at(i).value;
            if (i == 0) {
                minVal = maxVal = v;
            } else {
                maxVal = qMax(maxVal, v);
                minVal = qMin(minVal, v);
            }
        }
        if (qFuzzyCompare(maxVal, minVal)) {
            maxVal += 1.0;
            minVal -= 1.0;
        }
        QPainterPath path;
        for (int i = 0; i < data.count(); ++i) {
            double t = data.count() == 1 ? 0.0 : double(i) / double(data.count() - 1);
            double x = bounds.left() + t * bounds.width();
            double y =
                bounds.bottom() - ((data.dataPoints().at(i).value - minVal) / (maxVal - minVal)) * bounds.height();
            if (i == 0) {
                path.moveTo(x, y);
            } else {
                path.lineTo(x, y);
            }
        }

        painter->setPen(QPen(Qt::blue, 2));
        painter->drawPath(path);
    }
}

void ChartWidget::updateChart() { update(); }

} // namespace modules::frontend::widgets
