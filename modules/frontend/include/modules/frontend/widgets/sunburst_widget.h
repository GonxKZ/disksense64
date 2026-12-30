#ifndef MODULES_FRONTEND_WIDGETS_SUNBURST_WIDGET_H
#define MODULES_FRONTEND_WIDGETS_SUNBURST_WIDGET_H

#include <functional>

#include <QList>
#include <QString>
#include <QWidget>

namespace modules::frontend::widgets {

// A folder or a file, with what it takes up
struct SunburstNode {
    QString name;
    quint64 size = 0;
    QList<SunburstNode> children;
};

// Reads the disk, so call it from a background task. It stops halfway as soon as cancelled() says yes
SunburstNode readSunburst(const QString& folder, const std::function<bool()>& cancelled);

class SunburstWidget : public QWidget {
    Q_OBJECT

public:
    explicit SunburstWidget(QWidget* parent = nullptr);

    void setRoot(const SunburstNode& root);
    void clear();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    SunburstNode m_root;

    void drawRing(QPainter& painter, const QRectF& rect, const SunburstNode& node, int depth, double startAngle,
                  double spanAngle);
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::readSunburst;
using modules::frontend::widgets::SunburstNode;
using modules::frontend::widgets::SunburstWidget;

#endif // MODULES_FRONTEND_WIDGETS_SUNBURST_WIDGET_H
