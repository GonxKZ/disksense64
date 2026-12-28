#ifndef MODULES_FRONTEND_WIDGETS_SUNBURST_WIDGET_H
#define MODULES_FRONTEND_WIDGETS_SUNBURST_WIDGET_H

#include <QWidget>

#include <QFileInfo>
#include <QList>
#include <QString>

namespace modules::frontend::widgets {

class SunburstWidget : public QWidget {
    Q_OBJECT

public:
    explicit SunburstWidget(QWidget* parent = nullptr);

    void setRootDirectory(const QString& dir);
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct Node {
        QString name;
        quint64 size = 0;
        QList<Node> children;
    };

    Node m_root;

    void buildTree(const QString& dir, Node& out, int depth, int maxDepth);
    void drawRing(QPainter& painter, const QRectF& rect, const Node& node, int depth, int maxDepth, double startAngle,
                  double spanAngle);
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::SunburstWidget;

#endif // MODULES_FRONTEND_WIDGETS_SUNBURST_WIDGET_H
