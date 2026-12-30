#ifndef MODULES_FRONTEND_WIDGETS_TREEMAP_WIDGET_H
#define MODULES_FRONTEND_WIDGETS_TREEMAP_WIDGET_H

#include <QWidget>
#include <memory>

#include "core/gfx/treemap.h"

class QMouseEvent;
class QPaintEvent;
class QResizeEvent;
class QPainter;

namespace modules::frontend::widgets {

/**
 * The files as rectangles: the more a file takes up, the larger its rectangle is.
 */
class TreemapWidget : public QWidget {
    Q_OBJECT

public:
    explicit TreemapWidget(QWidget* parent = nullptr);
    ~TreemapWidget() override;

    void setTreemap(std::unique_ptr<TreemapNode> root);
    void clear();
    bool hasTreemap() const;
    int nodeCount() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    std::unique_ptr<TreemapNode> m_root;
    TreemapNode* m_hoveredNode;
    double m_zoomLevel;
    QPoint m_panOffset;
    QPoint m_lastMousePos;
    bool m_isPanning;

    void drawNode(QPainter& painter, const TreemapNode* node);
    TreemapNode* hitTest(const TreemapNode* node, const QPoint& pos) const;
    void updateZoomAndPan();
    QRectF nodeRectToWidgetRect(const Rect& nodeRect) const;
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::TreemapWidget;

#endif // MODULES_FRONTEND_WIDGETS_TREEMAP_WIDGET_H
