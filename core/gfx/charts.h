#ifndef CORE_GFX_CHARTS_H
#define CORE_GFX_CHARTS_H

#include <QObject>
#include <QVector>
#include <QColor>
#include <QRectF>
#include <QPointF>
#include <QString>
#include <QFont>
#include <QPen>
#include <QBrush>
#include <memory>

class ChartData {
public:
    struct DataPoint {
        QString label;
        double value;
        QColor color;
        
        DataPoint() : value(0.0) {}
        DataPoint(const QString& l, double v, const QColor& c = QColor())
            : label(l), value(v), color(c) {}
    };

public:
    ChartData();
    ~ChartData();
    
    void addDataPoint(const DataPoint& point);
    void addDataPoint(const QString& label, double value, const QColor& color = QColor());
    
    const QVector<DataPoint>& dataPoints() const;
    void clear();
    
    double totalValue() const;
    int count() const;

private:
    QVector<DataPoint> m_dataPoints;
};

// Base chart class
class Chart : public QObject {
    Q_OBJECT

public:
    explicit Chart(QObject *parent = nullptr);
    virtual ~Chart();
    
    // Chart properties
    QRectF bounds() const;
    void setBounds(const QRectF& bounds);
    
    QString title() const;
    void setTitle(const QString& title);
    
    QFont font() const;
    void setFont(const QFont& font);
    
    QColor backgroundColor() const;
    void setBackgroundColor(const QColor& color);
    
    // Data
    void setData(const ChartData& data);
    const ChartData& data() const;
    
    // Rendering
    virtual void render() = 0;
    virtual bool hitTest(const QPointF& point, int& dataIndex) = 0;

signals:
    void chartUpdated();
    void dataPointClicked(int index);
    void dataPointHovered(int index);

protected:
    QRectF m_bounds;
    QString m_title;
    QFont m_font;
    QColor m_backgroundColor;
    ChartData m_data;
};

// Pie chart implementation
class PieChart : public Chart {
    Q_OBJECT

public:
    explicit PieChart(QObject *parent = nullptr);
    ~PieChart() override;
    
    // Pie chart specific properties
    bool showLabels() const;
    void setShowLabels(bool show);
    
    double holeSize() const; // 0.0 = no hole, 1.0 = full hole
    void setHoleSize(double size);
    
    // Rendering
    void render() override;
    bool hitTest(const QPointF& point, int& dataIndex) override;

private:
    struct PieSlice {
        QRectF bounds;
        double startAngle;
        double spanAngle;
        QColor color;
        int dataIndex;
    };
    
    void calculateSlices();
    QColor generateSliceColor(int index) const;
    
    bool m_showLabels;
    double m_holeSize;
    QVector<PieSlice> m_slices;
};

// Bar chart implementation
class BarChart : public Chart {
    Q_OBJECT

public:
    enum Orientation {
        Vertical,
        Horizontal
    };

public:
    explicit BarChart(QObject *parent = nullptr);
    ~BarChart() override;
    
    // Bar chart specific properties
    Orientation orientation() const;
    void setOrientation(Orientation orientation);
    
    bool showValues() const;
    void setShowValues(bool show);
    
    double barSpacing() const;
    void setBarSpacing(double spacing);
    
    QColor barColor() const;
    void setBarColor(const QColor& color);
    
    // Rendering
    void render() override;
    bool hitTest(const QPointF& point, int& dataIndex) override;

private:
    struct Bar {
        QRectF bounds;
        QColor color;
        int dataIndex;
    };
    
    void calculateBars();
    QColor generateBarColor(int index) const;
    
    Orientation m_orientation;
    bool m_showValues;
    double m_barSpacing;
    QColor m_barColor;
    QVector<Bar> m_bars;
};

// Line chart implementation
class LineChart : public Chart {
    Q_OBJECT

public:
    explicit LineChart(QObject *parent = nullptr);
    ~LineChart() override;
    
    // Line chart specific properties
    QColor lineColor() const;
    void setLineColor(const QColor& color);
    
    int lineWidth() const;
    void setLineWidth(int width);
    
    bool showPoints() const;
    void setShowPoints(bool show);
    
    bool showGrid() const;
    void setShowGrid(bool show);
    
    // Axis properties
    QString xAxisLabel() const;
    void setXAxisLabel(const QString& label);
    
    QString yAxisLabel() const;
    void setYAxisLabel(const QString& label);
    
    // Rendering
    void render() override;
    bool hitTest(const QPointF& point, int& dataIndex) override;

private:
    struct Point {
        QPointF position;
        int dataIndex;
    };
    
    void calculatePoints();
    void calculateAxisRanges();
    
    QColor m_lineColor;
    int m_lineWidth;
    bool m_showPoints;
    bool m_showGrid;
    QString m_xAxisLabel;
    QString m_yAxisLabel;
    
    QVector<Point> m_points;
    double m_xMin, m_xMax, m_yMin, m_yMax;
};

// Chart factory
class ChartFactory : public QObject {
    Q_OBJECT

public:
    enum ChartType {
        Pie,
        Bar,
        Line
    };

public:
    explicit ChartFactory(QObject *parent = nullptr);
    ~ChartFactory() override;
    
    static std::unique_ptr<Chart> createChart(ChartType type, QObject *parent = nullptr);
    
    // Helper functions for common chart data
    static ChartData createFileTypeDistributionData(const QString& directoryPath);
    static ChartData createFileSizeDistributionData(const QString& directoryPath);
    static ChartData createFileAgeDistributionData(const QString& directoryPath);
};

#endif // CORE_GFX_CHARTS_H