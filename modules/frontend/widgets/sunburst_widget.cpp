#include "modules/frontend/widgets/sunburst_widget.h"

#include <QDir>
#include <QDirIterator>
#include <QPainter>
#include <QPaintEvent>
#include <QPainterPath>
#include <QtMath>

namespace modules::frontend::widgets {

SunburstWidget::SunburstWidget(QWidget* parent)
    : QWidget(parent) {
    setMinimumSize(400, 300);
}

void SunburstWidget::setRootDirectory(const QString& dir) {
    m_root = Node();
    m_root.name = QFileInfo(dir).fileName();
    if (m_root.name.isEmpty()) {
        m_root.name = dir;
    }
    buildTree(dir, m_root, 0, 4);
    update();
}

void SunburstWidget::clear() {
    m_root = Node();
    update();
}

void SunburstWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (m_root.children.isEmpty()) {
        painter.drawText(rect(), Qt::AlignCenter, tr("No data"));
        return;
    }

    QRectF bounds = rect().adjusted(20, 20, -20, -20);
    drawRing(painter, bounds, m_root, 0, 4, 0.0, 360.0);
}

void SunburstWidget::buildTree(const QString& dir, Node& out, int depth, int maxDepth) {
    if (depth > maxDepth) {
        return;
    }

    QDir directory(dir);
    const QFileInfoList entries = directory.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& entry : entries) {
        Node child;
        child.name = entry.fileName();
        if (entry.isDir()) {
            buildTree(entry.absoluteFilePath(), child, depth + 1, maxDepth);
        } else {
            child.size = entry.size();
        }
        out.children.append(child);
        out.size += child.size;
    }

    if (out.size == 0 && !out.children.isEmpty()) {
        out.size = out.children.size();
    }
}

void SunburstWidget::drawRing(QPainter& painter, const QRectF& rect, const Node& node, int depth, int maxDepth,
                              double startAngle, double spanAngle) {
    if (depth > maxDepth || node.children.isEmpty()) {
        return;
    }

    double radiusOuter = rect.width() / 2.0;
    double radiusInner = radiusOuter * 0.7;
    QPointF center = rect.center();

    double currentAngle = startAngle;
    for (const Node& child : node.children) {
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
            drawRing(painter, innerRect, child, depth + 1, maxDepth, currentAngle, angle);
        }

        currentAngle += angle;
    }
}

} // namespace modules::frontend::widgets
