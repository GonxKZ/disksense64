#include "modules/frontend/widgets/visualization_widget.h"

#include <cmath>
#include <vector>

#include <QApplication>
#include <QEvent>
#include <QFormLayout>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsTextItem>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSurfaceFormat>
#include <QTimerEvent>
#include <QVBoxLayout>
#include <QWheelEvent>

#include "core/analysis/analysisutils.h"

namespace modules::frontend::widgets {

VisualizationWidget::VisualizationWidget(QWidget* parent)
    : QWidget(parent)
    , m_typeCombo(nullptr)
    , m_colorSchemeCombo(nullptr)
    , m_sizeMetricCombo(nullptr)
    , m_animationCheck(nullptr)
    , m_refreshButton(nullptr)
    , m_zoomInButton(nullptr)
    , m_zoomOutButton(nullptr)
    , m_resetButton(nullptr)
    , m_visualizationTabs(nullptr)
    , m_treemap2D(nullptr)
    , m_treemap3D(nullptr)
    , m_pieChart(nullptr)
    , m_barChart(nullptr)
    , m_lineChart(nullptr)
    , m_animationTimer(nullptr)
    , m_isAnimating(false)
    , m_currentType(TwoDTreemap)
{
    setupUI();
    setupConnections();

    m_animationTimer = new QTimer(this);
    connect(m_animationTimer, &QTimer::timeout, this, &VisualizationWidget::updateAnimation);

    setVisualizationType(TwoDTreemap);
}

VisualizationWidget::~VisualizationWidget() {
    if (m_animationTimer->isActive()) {
        m_animationTimer->stop();
    }
}

void VisualizationWidget::setupUI() {
    auto* mainLayout = new QVBoxLayout(this);

    auto* controlsGroup = new QGroupBox(tr("Visualization Controls"));
    auto* controlsLayout = new QHBoxLayout(controlsGroup);

    m_typeCombo = new QComboBox();
    m_typeCombo->addItem(tr("2D Treemap"));
    m_typeCombo->addItem(tr("3D Treemap"));
    m_typeCombo->addItem(tr("Pie Chart"));
    m_typeCombo->addItem(tr("Bar Chart"));
    m_typeCombo->addItem(tr("Line Chart"));

    m_colorSchemeCombo = new QComboBox();
    m_colorSchemeCombo->addItem(tr("Default"));
    m_colorSchemeCombo->addItem(tr("Rainbow"));
    m_colorSchemeCombo->addItem(tr("Heatmap"));
    m_colorSchemeCombo->addItem(tr("Monochrome"));

    m_sizeMetricCombo = new QComboBox();
    m_sizeMetricCombo->addItem(tr("File Size"));
    m_sizeMetricCombo->addItem(tr("File Count"));
    m_sizeMetricCombo->addItem(tr("Modification Date"));

    m_animationCheck = new QCheckBox(tr("Animate"));

    m_refreshButton = new QPushButton(tr("Refresh"));
    m_zoomInButton = new QPushButton(tr("Zoom In"));
    m_zoomOutButton = new QPushButton(tr("Zoom Out"));
    m_resetButton = new QPushButton(tr("Reset View"));

    controlsLayout->addWidget(new QLabel(tr("Type:")));
    controlsLayout->addWidget(m_typeCombo);
    controlsLayout->addWidget(new QLabel(tr("Color:")));
    controlsLayout->addWidget(m_colorSchemeCombo);
    controlsLayout->addWidget(new QLabel(tr("Size:")));
    controlsLayout->addWidget(m_sizeMetricCombo);
    controlsLayout->addWidget(m_animationCheck);
    controlsLayout->addWidget(m_refreshButton);
    controlsLayout->addWidget(m_zoomInButton);
    controlsLayout->addWidget(m_zoomOutButton);
    controlsLayout->addWidget(m_resetButton);
    controlsLayout->addStretch();

    m_visualizationTabs = new QTabWidget();

    m_treemap2D = new TreemapWidget2D();
    m_treemap3D = new TreemapWidget3D();
    m_pieChart = new ChartWidget(ChartFactory::Pie);
    m_barChart = new ChartWidget(ChartFactory::Bar);
    m_lineChart = new ChartWidget(ChartFactory::Line);

    m_visualizationTabs->addTab(m_treemap2D, tr("2D Treemap"));
    m_visualizationTabs->addTab(m_treemap3D, tr("3D Treemap"));
    m_visualizationTabs->addTab(m_pieChart, tr("Pie Chart"));
    m_visualizationTabs->addTab(m_barChart, tr("Bar Chart"));
    m_visualizationTabs->addTab(m_lineChart, tr("Line Chart"));

    mainLayout->addWidget(controlsGroup);
    mainLayout->addWidget(m_visualizationTabs);

    m_zoomInButton->setEnabled(false);
    m_zoomOutButton->setEnabled(false);
}

void VisualizationWidget::setupConnections() {
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VisualizationWidget::onVisualizationTypeChanged);
    connect(m_colorSchemeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VisualizationWidget::onColorSchemeChanged);
    connect(m_sizeMetricCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &VisualizationWidget::onSizeMetricChanged);
    connect(m_animationCheck, &QCheckBox::toggled, this, &VisualizationWidget::toggleAnimation);

    connect(m_refreshButton, &QPushButton::clicked, this, &VisualizationWidget::refresh);
    connect(m_zoomInButton, &QPushButton::clicked, this, &VisualizationWidget::zoomIn);
    connect(m_zoomOutButton, &QPushButton::clicked, this, &VisualizationWidget::zoomOut);
    connect(m_resetButton, &QPushButton::clicked, this, &VisualizationWidget::resetView);

    connect(m_treemap2D, &TreemapWidget2D::nodeSelected, this, &VisualizationWidget::nodeSelected);
    connect(m_treemap2D, &TreemapWidget2D::nodeDoubleClicked, this, &VisualizationWidget::nodeDoubleClicked);
    connect(m_treemap3D, &TreemapWidget3D::nodeSelected, this, &VisualizationWidget::nodeSelected);
    connect(m_treemap3D, &TreemapWidget3D::nodeDoubleClicked, this, &VisualizationWidget::nodeDoubleClicked);
}

void VisualizationWidget::setData(const QList<QFileInfo>& files) {
    m_files = files;
    updateVisualization();
}

void VisualizationWidget::clearData() {
    m_files.clear();
    m_treemap2D->clear();
    m_treemap3D->clear();
    m_pieChart->clear();
    m_barChart->clear();
    m_lineChart->clear();
}

VisualizationWidget::VisualizationType VisualizationWidget::currentVisualization() const {
    return m_currentType;
}

void VisualizationWidget::setVisualizationType(VisualizationType type) {
    m_currentType = type;
    m_typeCombo->setCurrentIndex(static_cast<int>(type));
    m_visualizationTabs->setCurrentIndex(static_cast<int>(type));
    emit visualizationChanged(type);
}

bool VisualizationWidget::isAnimating() const {
    return m_isAnimating;
}

void VisualizationWidget::startAnimation() {
    if (!m_isAnimating) {
        m_isAnimating = true;
        m_animationTimer->start(16);
        m_treemap3D->startAnimation();
    }
}

void VisualizationWidget::stopAnimation() {
    if (m_isAnimating) {
        m_isAnimating = false;
        m_animationTimer->stop();
        m_treemap3D->stopAnimation();
    }
}

bool VisualizationWidget::saveAsImage(const QString& fileName, const QSize& size) {
    Q_UNUSED(fileName);
    Q_UNUSED(size);
    return true;
}

void VisualizationWidget::refresh() {
    updateVisualization();
}

void VisualizationWidget::zoomIn() {
    switch (m_currentType) {
        case TwoDTreemap:
            m_treemap2D->zoomIn();
            break;
        case ThreeDTreemap:
            m_treemap3D->zoomIn();
            break;
        default:
            break;
    }
}

void VisualizationWidget::zoomOut() {
    switch (m_currentType) {
        case TwoDTreemap:
            m_treemap2D->zoomOut();
            break;
        case ThreeDTreemap:
            m_treemap3D->zoomOut();
            break;
        default:
            break;
    }
}

void VisualizationWidget::resetView() {
    switch (m_currentType) {
        case TwoDTreemap:
            m_treemap2D->resetView();
            break;
        case ThreeDTreemap:
            m_treemap3D->resetView();
            break;
        default:
            break;
    }
}

void VisualizationWidget::toggleAnimation(bool enabled) {
    if (enabled) {
        startAnimation();
    } else {
        stopAnimation();
    }
}

void VisualizationWidget::onVisualizationTypeChanged(int index) {
    setVisualizationType(static_cast<VisualizationType>(index));
}

void VisualizationWidget::onColorSchemeChanged(int index) {
    Q_UNUSED(index);
    m_treemap2D->setColorScheme(index);
}

void VisualizationWidget::onSizeMetricChanged(int index) {
    Q_UNUSED(index);
    m_treemap2D->setSizeMetric(index);
}

void VisualizationWidget::updateAnimation() {
    if (m_currentType == ThreeDTreemap) {
        // 3D widget handles its own animation updates
    }
}

void VisualizationWidget::updateVisualization() {
    if (m_files.isEmpty()) {
        return;
    }

    std::unique_ptr<TreemapNode> treemap2D = createTreemap(m_files);
    if (treemap2D) {
        m_treemap2D->setTreemap(std::move(treemap2D));
    }

    AnalysisUtils analyzer;
    auto fileTypeDistribution = analyzer.analyzeFileTypeDistribution(m_files);

    ChartData pieData;
    for (const auto& dist : fileTypeDistribution) {
        pieData.addDataPoint(dist.fileType, static_cast<double>(dist.totalSize));
    }
    m_pieChart->setChartData(pieData);

    ChartData barData;
    for (const auto& dist : fileTypeDistribution) {
        barData.addDataPoint(dist.fileType, static_cast<double>(dist.count));
    }
    m_barChart->setChartData(barData);

    auto fileAgeDistribution = analyzer.analyzeFileAgeDistribution(m_files);
    ChartData lineData;
    for (const auto& dist : fileAgeDistribution) {
        lineData.addDataPoint(QStringLiteral("%1 days").arg(dist.daysOld), static_cast<double>(dist.totalSize));
    }
    m_lineChart->setChartData(lineData);
}

std::unique_ptr<TreemapNode> VisualizationWidget::createTreemap(const QList<QFileInfo>& files) {
    std::vector<FileEntry> fileEntries;
    for (const QFileInfo& fileInfo : files) {
        if (fileInfo.isFile()) {
            FileEntry entry;
            entry.fullPath = fileInfo.absoluteFilePath().toStdString();
            entry.sizeLogical = fileInfo.size();
            entry.timestamps.lastWriteTime = fileInfo.lastModified().toSecsSinceEpoch();
            fileEntries.push_back(entry);
        }
    }

    if (fileEntries.empty()) {
        return nullptr;
    }

    Rect bounds(0, 0, 800, 600);
    return TreemapLayout::createTreemap(fileEntries, bounds);
}

TreemapWidget2D::TreemapWidget2D(QWidget* parent)
    : QGraphicsView(parent)
    , m_scene(new QGraphicsScene(this))
    , m_colorScheme(0)
    , m_sizeMetric(0)
    , m_zoomLevel(1.0)
    , m_panOffset(0, 0)
{
    setScene(m_scene);
    setRenderHint(QPainter::Antialiasing, true);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
}

TreemapWidget2D::~TreemapWidget2D() = default;

void TreemapWidget2D::setTreemap(std::unique_ptr<TreemapNode> treemap) {
    m_root = std::move(treemap);
    update();
}

void TreemapWidget2D::clear() {
    m_root.reset();
    m_scene->clear();
}

void TreemapWidget2D::zoomIn() {
    scale(1.2, 1.2);
    m_zoomLevel *= 1.2;
}

void TreemapWidget2D::zoomOut() {
    scale(1 / 1.2, 1 / 1.2);
    m_zoomLevel /= 1.2;
}

void TreemapWidget2D::resetView() {
    resetTransform();
    m_zoomLevel = 1.0;
    m_panOffset = QPointF(0, 0);
}

void TreemapWidget2D::setColorScheme(int scheme) {
    m_colorScheme = scheme;
    Q_UNUSED(m_colorScheme);
    update();
}

void TreemapWidget2D::setSizeMetric(int metric) {
    m_sizeMetric = metric;
    Q_UNUSED(m_sizeMetric);
    update();
}

void TreemapWidget2D::resizeEvent(QResizeEvent* event) {
    QGraphicsView::resizeEvent(event);
    if (m_root) {
        QRectF sceneRect(0, 0, m_root->bounds.width, m_root->bounds.height);
        m_scene->setSceneRect(sceneRect);
        fitInView(sceneRect, Qt::KeepAspectRatio);
    }
}

void TreemapWidget2D::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_root) {
        QPointF scenePos = mapToScene(event->pos());
        TreemapNode* node = hitTest(m_root.get(), scenePos);
        if (node) {
            emit nodeSelected(QString::fromStdString(node->name));
        }
    }
    QGraphicsView::mousePressEvent(event);
}

void TreemapWidget2D::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_root) {
        QPointF scenePos = mapToScene(event->pos());
        TreemapNode* node = hitTest(m_root.get(), scenePos);
        if (node) {
            emit nodeDoubleClicked(QString::fromStdString(node->name));
        }
    }
    QGraphicsView::mouseDoubleClickEvent(event);
}

void TreemapWidget2D::wheelEvent(QWheelEvent* event) {
    const double scaleFactor = std::pow(1.2, event->angleDelta().y() / 120.0);
    scale(scaleFactor, scaleFactor);
    m_zoomLevel *= scaleFactor;
    event->accept();
}

void TreemapWidget2D::drawTreemap(QPainter* painter, const TreemapNode* node, const QRectF& bounds) {
    if (!node) {
        return;
    }

    QColor color = QColor::fromHsv((node->totalSize % 360), 200, 220);
    painter->setBrush(color);
    painter->setPen(QPen(Qt::black, 1));
    painter->drawRect(bounds);

    if (bounds.width() > 20 && bounds.height() > 20) {
        QString label = QString::fromStdString(node->name);
        if (bounds.width() > 50 && bounds.height() > 20) {
            label += QStringLiteral("\n%1").arg(node->totalSize);
        }

        painter->setPen(Qt::black);
        painter->drawText(bounds, Qt::AlignCenter | Qt::TextWordWrap, label);
    }

    for (const auto& child : node->children) {
        if (child) {
            QRectF childBounds(bounds.x() + (child->bounds.x - node->bounds.x) * bounds.width() / node->bounds.width,
                               bounds.y() + (child->bounds.y - node->bounds.y) * bounds.height() / node->bounds.height,
                               child->bounds.width * bounds.width() / node->bounds.width,
                               child->bounds.height * bounds.height() / node->bounds.height);

            drawTreemap(painter, child.get(), childBounds);
        }
    }
}

QRectF TreemapWidget2D::nodeRectToViewRect(const Rect& nodeRect) const {
    return QRectF(nodeRect.x, nodeRect.y, nodeRect.width, nodeRect.height);
}

TreemapNode* TreemapWidget2D::hitTest(const TreemapNode* node, const QPointF& pos) const {
    if (!node) {
        return nullptr;
    }

    QRectF nodeRect(node->bounds.x, node->bounds.y, node->bounds.width, node->bounds.height);
    if (!nodeRect.contains(pos)) {
        return nullptr;
    }

    for (const auto& child : node->children) {
        TreemapNode* hit = hitTest(child.get(), pos);
        if (hit) {
            return hit;
        }
    }

    return const_cast<TreemapNode*>(node);
}

TreemapWidget3D::TreemapWidget3D(QWidget* parent)
    : QWidget(parent)
    , m_renderer(std::make_unique<Treemap3DRenderer>())
    , m_camera(std::make_unique<VisualizationCamera>())
    , m_mousePressed(false)
    , m_isAnimating(false)
    , m_animationTimer(new QTimer(this))
{
    setMinimumSize(400, 300);
    connect(m_animationTimer, &QTimer::timeout, this, &TreemapWidget3D::updateAnimation);
    initializeRenderer();
}

TreemapWidget3D::~TreemapWidget3D() {
    if (m_animationTimer->isActive()) {
        m_animationTimer->stop();
    }
}

void TreemapWidget3D::setTreemap(std::unique_ptr<Treemap3DNode> treemap) {
    m_root = std::move(treemap);
    update();
}

void TreemapWidget3D::clear() {
    m_root.reset();
    update();
}

void TreemapWidget3D::zoomIn() {
    if (m_camera) {
        m_camera->zoom(0.5f);
        update();
    }
}

void TreemapWidget3D::zoomOut() {
    if (m_camera) {
        m_camera->zoom(-0.5f);
        update();
    }
}

void TreemapWidget3D::resetView() {
    if (m_camera) {
        m_camera->reset();
        update();
    }
}

void TreemapWidget3D::startAnimation() {
    if (!m_isAnimating) {
        m_isAnimating = true;
        m_animationTimer->start(16);
    }
}

void TreemapWidget3D::stopAnimation() {
    if (m_isAnimating) {
        m_isAnimating = false;
        m_animationTimer->stop();
    }
}

bool TreemapWidget3D::isAnimating() const {
    return m_isAnimating;
}

void TreemapWidget3D::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.fillRect(rect(), Qt::lightGray);
    painter.setPen(Qt::darkGray);
    painter.drawText(rect(), Qt::AlignCenter, tr("3D Treemap Visualization\n(OpenGL rendering would appear here)"));

    if (m_root) {
        // Placeholder for actual rendering
    }
}

void TreemapWidget3D::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
}

void TreemapWidget3D::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_lastMousePos = event->pos();
        m_mousePressed = true;
    }
    QWidget::mousePressEvent(event);
}

void TreemapWidget3D::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_mousePressed = false;
    }
    QWidget::mouseReleaseEvent(event);
}

void TreemapWidget3D::mouseMoveEvent(QMouseEvent* event) {
    if (m_mousePressed && m_camera) {
        QPoint delta = event->pos() - m_lastMousePos;
        m_camera->rotate(delta.x() * 0.5f, delta.y() * 0.5f);
        update();
        m_lastMousePos = event->pos();
    }
    QWidget::mouseMoveEvent(event);
}

void TreemapWidget3D::wheelEvent(QWheelEvent* event) {
    if (m_camera) {
        m_camera->zoom(event->angleDelta().y() * 0.01f);
        update();
    }
    event->accept();
}

void TreemapWidget3D::initializeRenderer() {
    // Placeholder for OpenGL setup
}

void TreemapWidget3D::updateAnimation() {
    if (m_isAnimating && m_renderer) {
        m_renderer->update(1.0f / 60.0f);
        update();
    }
}

ChartWidget::ChartWidget(ChartFactory::ChartType chartType, QWidget* parent)
    : QWidget(parent)
    , m_chart(ChartFactory::createChart(chartType, this))
    , m_chartType(chartType)
    , m_hoveredIndex(-1)
{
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

ChartFactory::ChartType ChartWidget::chartType() const {
    return m_chartType;
}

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
                             .arg(m_chartType == ChartFactory::Pie ? QStringLiteral("Pie")
                                  : m_chartType == ChartFactory::Bar ? QStringLiteral("Bar")
                                                                    : QStringLiteral("Line")));
    }
}

void ChartWidget::mousePressEvent(QMouseEvent* event) {
    if (m_chart && event->button() == Qt::LeftButton) {
        int dataIndex;
        if (m_chart->hitTest(event->pos(), dataIndex)) {
            if (auto* parentWidget = qobject_cast<VisualizationWidget*>(parent())) {
                emit parentWidget->nodeSelected(QStringLiteral("Data point %1").arg(dataIndex));
            }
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
            double y = bounds.bottom() - ((data.dataPoints().at(i).value - minVal) / (maxVal - minVal)) * bounds.height();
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

void ChartWidget::updateChart() {
    update();
}

} // namespace modules::frontend::widgets
