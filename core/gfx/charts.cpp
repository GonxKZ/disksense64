#include "charts.h"
#include <QApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QDateTime>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <algorithm>

// ChartData implementation
ChartData::ChartData() {
}

ChartData::~ChartData() {
}

void ChartData::addDataPoint(const DataPoint& point) {
    m_dataPoints.append(point);
}

void ChartData::addDataPoint(const QString& label, double value, const QColor& color) {
    m_dataPoints.append(DataPoint(label, value, color));
}

const QVector<ChartData::DataPoint>& ChartData::dataPoints() const {
    return m_dataPoints;
}

void ChartData::clear() {
    m_dataPoints.clear();
}

double ChartData::totalValue() const {
    double total = 0.0;
    for (const DataPoint& point : m_dataPoints) {
        total += point.value;
    }
    return total;
}

int ChartData::count() const {
    return m_dataPoints.size();
}

// Chart implementation
Chart::Chart(QObject *parent)
    : QObject(parent)
    , m_bounds(0, 0, 400, 300)
    , m_font(QApplication::font())
    , m_backgroundColor(Qt::white)
{
}

Chart::~Chart() {
}

QRectF Chart::bounds() const {
    return m_bounds;
}

void Chart::setBounds(const QRectF& bounds) {
    m_bounds = bounds;
    emit chartUpdated();
}

QString Chart::title() const {
    return m_title;
}

void Chart::setTitle(const QString& title) {
    m_title = title;
    emit chartUpdated();
}

QFont Chart::font() const {
    return m_font;
}

void Chart::setFont(const QFont& font) {
    m_font = font;
    emit chartUpdated();
}

QColor Chart::backgroundColor() const {
    return m_backgroundColor;
}

void Chart::setBackgroundColor(const QColor& color) {
    m_backgroundColor = color;
    emit chartUpdated();
}

void Chart::setData(const ChartData& data) {
    m_data = data;
    emit chartUpdated();
}

const ChartData& Chart::data() const {
    return m_data;
}

// PieChart implementation
PieChart::PieChart(QObject *parent)
    : Chart(parent)
    , m_showLabels(true)
    , m_holeSize(0.0)
{
}

PieChart::~PieChart() {
}

bool PieChart::showLabels() const {
    return m_showLabels;
}

void PieChart::setShowLabels(bool show) {
    m_showLabels = show;
    emit chartUpdated();
}

double PieChart::holeSize() const {
    return m_holeSize;
}

void PieChart::setHoleSize(double size) {
    m_holeSize = qBound(0.0, size, 1.0);
    emit chartUpdated();
}

void PieChart::render() {
    calculateSlices();
    // In a real implementation, this would use QPainter or OpenGL to render the chart
}

bool PieChart::hitTest(const QPointF& point, int& dataIndex) {
    // Check if point is inside any slice
    for (const PieSlice& slice : m_slices) {
        // Simplified hit test - in a real implementation, this would check if the point
        // is within the arc of the slice
        if (slice.bounds.contains(point)) {
            dataIndex = slice.dataIndex;
            return true;
        }
    }
    
    dataIndex = -1;
    return false;
}

void PieChart::calculateSlices() {
    m_slices.clear();
    
    if (m_data.count() == 0) {
        return;
    }
    
    double total = m_data.totalValue();
    if (total <= 0) {
        return;
    }
    
    // Calculate center and radius
    QPointF center(m_bounds.center());
    double radius = qMin(m_bounds.width(), m_bounds.height()) * 0.4;
    
    // Adjust for hole size
    double innerRadius = radius * m_holeSize;
    
    // Calculate slices
    double currentAngle = 0.0;
    for (int i = 0; i < m_data.count(); ++i) {
        const ChartData::DataPoint& point = m_data.dataPoints().at(i);
        double spanAngle = (point.value / total) * 360.0;
        
        PieSlice slice;
        slice.bounds = m_bounds;
        slice.startAngle = currentAngle;
        slice.spanAngle = spanAngle;
        slice.color = point.color.isValid() ? point.color : generateSliceColor(i);
        slice.dataIndex = i;
        
        m_slices.append(slice);
        currentAngle += spanAngle;
    }
}

QColor PieChart::generateSliceColor(int index) const {
    // Generate evenly distributed colors
    int hue = (index * 360) / qMax(1, m_data.count());
    return QColor::fromHsv(hue, 200, 220);
}

// BarChart implementation
BarChart::BarChart(QObject *parent)
    : Chart(parent)
    , m_orientation(Vertical)
    , m_showValues(true)
    , m_barSpacing(5.0)
    , m_barColor(Qt::blue)
{
}

BarChart::~BarChart() {
}

BarChart::Orientation BarChart::orientation() const {
    return m_orientation;
}

void BarChart::setOrientation(Orientation orientation) {
    m_orientation = orientation;
    emit chartUpdated();
}

bool BarChart::showValues() const {
    return m_showValues;
}

void BarChart::setShowValues(bool show) {
    m_showValues = show;
    emit chartUpdated();
}

double BarChart::barSpacing() const {
    return m_barSpacing;
}

void BarChart::setBarSpacing(double spacing) {
    m_barSpacing = spacing;
    emit chartUpdated();
}

QColor BarChart::barColor() const {
    return m_barColor;
}

void BarChart::setBarColor(const QColor& color) {
    m_barColor = color;
    emit chartUpdated();
}

void BarChart::render() {
    calculateBars();
    // In a real implementation, this would use QPainter or OpenGL to render the chart
}

bool BarChart::hitTest(const QPointF& point, int& dataIndex) {
    // Check if point is inside any bar
    for (const Bar& bar : m_bars) {
        if (bar.bounds.contains(point)) {
            dataIndex = bar.dataIndex;
            return true;
        }
    }
    
    dataIndex = -1;
    return false;
}

void BarChart::calculateBars() {
    m_bars.clear();
    
    if (m_data.count() == 0) {
        return;
    }
    
    double total = m_data.totalValue();
    if (total <= 0) {
        return;
    }
    
    if (m_orientation == Vertical) {
        // Vertical bar chart
        double barWidth = (m_bounds.width() - (m_data.count() + 1) * m_barSpacing) / m_data.count();
        double maxValue = 0;
        
        // Find maximum value for scaling
        for (const ChartData::DataPoint& point : m_data.dataPoints()) {
            maxValue = qMax(maxValue, point.value);
        }
        
        double x = m_bounds.left() + m_barSpacing;
        for (int i = 0; i < m_data.count(); ++i) {
            const ChartData::DataPoint& point = m_data.dataPoints().at(i);
            double barHeight = (point.value / maxValue) * (m_bounds.height() - 40); // Leave space for labels
            
            Bar bar;
            bar.bounds = QRectF(x, m_bounds.bottom() - barHeight, barWidth, barHeight);
            bar.color = point.color.isValid() ? point.color : generateBarColor(i);
            bar.dataIndex = i;
            
            m_bars.append(bar);
            x += barWidth + m_barSpacing;
        }
    } else {
        // Horizontal bar chart
        double barHeight = (m_bounds.height() - (m_data.count() + 1) * m_barSpacing) / m_data.count();
        double maxValue = 0;
        
        // Find maximum value for scaling
        for (const ChartData::DataPoint& point : m_data.dataPoints()) {
            maxValue = qMax(maxValue, point.value);
        }
        
        double y = m_bounds.top() + m_barSpacing;
        for (int i = 0; i < m_data.count(); ++i) {
            const ChartData::DataPoint& point = m_data.dataPoints().at(i);
            double barWidth = (point.value / maxValue) * (m_bounds.width() - 40); // Leave space for labels
            
            Bar bar;
            bar.bounds = QRectF(m_bounds.left(), y, barWidth, barHeight);
            bar.color = point.color.isValid() ? point.color : generateBarColor(i);
            bar.dataIndex = i;
            
            m_bars.append(bar);
            y += barHeight + m_barSpacing;
        }
    }
}

QColor BarChart::generateBarColor(int index) const {
    // Generate evenly distributed colors
    int hue = (index * 360) / qMax(1, m_data.count());
    return QColor::fromHsv(hue, 200, 220);
}

// LineChart implementation
LineChart::LineChart(QObject *parent)
    : Chart(parent)
    , m_lineColor(Qt::blue)
    , m_lineWidth(2)
    , m_showPoints(true)
    , m_showGrid(true)
    , m_xMin(0), m_xMax(0), m_yMin(0), m_yMax(0)
{
}

LineChart::~LineChart() {
}

QColor LineChart::lineColor() const {
    return m_lineColor;
}

void LineChart::setLineColor(const QColor& color) {
    m_lineColor = color;
    emit chartUpdated();
}

int LineChart::lineWidth() const {
    return m_lineWidth;
}

void LineChart::setLineWidth(int width) {
    m_lineWidth = width;
    emit chartUpdated();
}

bool LineChart::showPoints() const {
    return m_showPoints;
}

void LineChart::setShowPoints(bool show) {
    m_showPoints = show;
    emit chartUpdated();
}

bool LineChart::showGrid() const {
    return m_showGrid;
}

void LineChart::setShowGrid(bool show) {
    m_showGrid = show;
    emit chartUpdated();
}

QString LineChart::xAxisLabel() const {
    return m_xAxisLabel;
}

void LineChart::setXAxisLabel(const QString& label) {
    m_xAxisLabel = label;
    emit chartUpdated();
}

QString LineChart::yAxisLabel() const {
    return m_yAxisLabel;
}

void LineChart::setYAxisLabel(const QString& label) {
    m_yAxisLabel = label;
    emit chartUpdated();
}

void LineChart::render() {
    calculateAxisRanges();
    calculatePoints();
    // In a real implementation, this would use QPainter or OpenGL to render the chart
}

bool LineChart::hitTest(const QPointF& point, int& dataIndex) {
    // Check if point is near any data point
    const double hitRadius = 10.0; // pixels
    
    for (const Point& p : m_points) {
        double distance = QLineF(point, p.position).length();
        if (distance <= hitRadius) {
            dataIndex = p.dataIndex;
            return true;
        }
    }
    
    dataIndex = -1;
    return false;
}

void LineChart::calculatePoints() {
    m_points.clear();
    
    if (m_data.count() == 0) {
        return;
    }
    
    // Calculate plot area (leave margins for labels)
    QRectF plotArea = m_bounds.adjusted(40, 20, -20, -40);
    
    double xRange = m_xMax - m_xMin;
    double yRange = m_yMax - m_yMin;
    
    if (xRange <= 0 || yRange <= 0) {
        return;
    }
    
    // Calculate points
    for (int i = 0; i < m_data.count(); ++i) {
        const ChartData::DataPoint& point = m_data.dataPoints().at(i);
        
        // For simplicity, we'll use the index as the X value
        double xValue = i;
        double yValue = point.value;
        
        // Normalize to plot area
        double x = plotArea.left() + ((xValue - m_xMin) / xRange) * plotArea.width();
        double y = plotArea.bottom() - ((yValue - m_yMin) / yRange) * plotArea.height();
        
        Point p;
        p.position = QPointF(x, y);
        p.dataIndex = i;
        
        m_points.append(p);
    }
}

void LineChart::calculateAxisRanges() {
    if (m_data.count() == 0) {
        m_xMin = m_xMax = m_yMin = m_yMax = 0;
        return;
    }
    
    // X-axis range (using indices)
    m_xMin = 0;
    m_xMax = m_data.count() - 1;
    
    // Y-axis range
    m_yMin = m_yMax = m_data.dataPoints().first().value;
    
    for (const ChartData::DataPoint& point : m_data.dataPoints()) {
        m_yMin = qMin(m_yMin, point.value);
        m_yMax = qMax(m_yMax, point.value);
    }
    
    // Add some padding
    double yRange = m_yMax - m_yMin;
    if (yRange > 0) {
        m_yMin -= yRange * 0.05;
        m_yMax += yRange * 0.05;
    } else {
        m_yMin -= 1;
        m_yMax += 1;
    }
}

// ChartFactory implementation
ChartFactory::ChartFactory(QObject *parent)
    : QObject(parent)
{
}

ChartFactory::~ChartFactory() {
}

std::unique_ptr<Chart> ChartFactory::createChart(ChartType type, QObject *parent) {
    switch (type) {
        case Pie:
            return std::make_unique<PieChart>(parent);
        case Bar:
            return std::make_unique<BarChart>(parent);
        case Line:
            return std::make_unique<LineChart>(parent);
        default:
            return nullptr;
    }
}

ChartData ChartFactory::createFileTypeDistributionData(const QString& directoryPath) {
    Q_UNUSED(directoryPath);
    ChartData data;
    
    // In a real implementation, this would scan the directory and analyze file types
    // For now, we'll add some sample data
    data.addDataPoint("Documents", 35.5, QColor(255, 99, 132));
    data.addDataPoint("Images", 25.3, QColor(54, 162, 235));
    data.addDataPoint("Videos", 15.2, QColor(255, 205, 86));
    data.addDataPoint("Audio", 10.8, QColor(75, 192, 192));
    data.addDataPoint("Archives", 8.1, QColor(153, 102, 255));
    data.addDataPoint("Other", 5.1, QColor(201, 203, 207));
    
    return data;
}

ChartData ChartFactory::createFileSizeDistributionData(const QString& directoryPath) {
    Q_UNUSED(directoryPath);
    ChartData data;
    
    // In a real implementation, this would scan the directory and analyze file sizes
    // For now, we'll add some sample data
    data.addDataPoint("0-1KB", 45.2, QColor(255, 99, 132));
    data.addDataPoint("1KB-1MB", 35.7, QColor(54, 162, 235));
    data.addDataPoint("1MB-10MB", 12.8, QColor(255, 205, 86));
    data.addDataPoint("10MB-100MB", 4.9, QColor(75, 192, 192));
    data.addDataPoint("100MB+", 1.4, QColor(153, 102, 255));
    
    return data;
}

ChartData ChartFactory::createFileAgeDistributionData(const QString& directoryPath) {
    Q_UNUSED(directoryPath);
    ChartData data;
    
    // In a real implementation, this would scan the directory and analyze file ages
    // For now, we'll add some sample data
    data.addDataPoint("0-30 days", 30.5, QColor(255, 99, 132));
    data.addDataPoint("31-90 days", 25.3, QColor(54, 162, 235));
    data.addDataPoint("91-365 days", 22.7, QColor(255, 205, 86));
    data.addDataPoint("1-2 years", 15.8, QColor(75, 192, 192));
    data.addDataPoint("2+ years", 5.7, QColor(153, 102, 255));
    
    return data;
}