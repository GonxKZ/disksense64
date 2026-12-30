#include "modules/frontend/widgets/sunburst_widget.h"

#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>

namespace modules::frontend::widgets {

// How many rings there are, from the folder that has been chosen inwards
static const int maxDepth = 4;

static void addChildren(const QString& folder, SunburstNode& node, int depth, const std::function<bool()>& cancelled) {
    if (depth > maxDepth)
        return;

    const QFileInfoList entries = QDir(folder).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& entry : entries) {
        if (cancelled())
            return;
        SunburstNode child;
        child.name = entry.fileName();
        if (entry.isDir())
            addChildren(entry.absoluteFilePath(), child, depth + 1, cancelled);
        else
            child.size = entry.size();
        node.size += child.size;
        node.children.append(child);
    }

    if (node.size == 0)
        node.size = node.children.size();
}

SunburstNode readSunburst(const QString& folder, const std::function<bool()>& cancelled) {
    SunburstNode root;
    root.name = QFileInfo(folder).fileName();
    addChildren(folder, root, 0, cancelled);
    return root;
}

SunburstWidget::SunburstWidget(QWidget* parent)
    : QWidget(parent) {
    setMinimumSize(400, 300);
}

void SunburstWidget::setRoot(const SunburstNode& root) {
    m_root = root;
    update();
}

void SunburstWidget::clear() { setRoot({}); }

void SunburstWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (m_root.children.isEmpty()) {
        painter.drawText(rect(), Qt::AlignCenter, tr("No data"));
        return;
    }

    QRectF bounds = rect().adjusted(20, 20, -20, -20);
    drawRing(painter, bounds, m_root, 0, 0.0, 360.0);
}

void SunburstWidget::drawRing(QPainter& painter, const QRectF& rect, const SunburstNode& node, int depth,
                              double startAngle, double spanAngle) {
    if (depth > maxDepth || node.children.isEmpty()) {
        return;
    }

    double radiusOuter = rect.width() / 2.0;
    double radiusInner = radiusOuter * 0.7;
    QPointF center = rect.center();

    double currentAngle = startAngle;
    for (const SunburstNode& child : node.children) {
        if (child.size == 0 || node.size == 0) {
            continue;
        }

        double angle = spanAngle * (double(child.size) / double(node.size));
        QColor color = QColor::fromHsv(static_cast<int>((child.name.size() * 37) % 360), 200, 220);
        painter.setBrush(color);
        painter.setPen(Qt::NoPen);

        QPainterPath slice;
        slice.moveTo(center);
        slice.arcTo(QRectF(center.x() - radiusOuter, center.y() - radiusOuter, radiusOuter * 2, radiusOuter * 2),
                    currentAngle, angle);
        slice.lineTo(center);
        slice.closeSubpath();
        painter.drawPath(slice);

        if (!child.children.isEmpty()) {
            QRectF innerRect(center.x() - radiusInner, center.y() - radiusInner, radiusInner * 2, radiusInner * 2);
            drawRing(painter, innerRect, child, depth + 1, currentAngle, angle);
        }

        currentAngle += angle;
    }
}

} // namespace modules::frontend::widgets
