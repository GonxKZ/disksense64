#ifndef MODULES_FRONTEND_WIDGETS_PROGRESS_ROW_H
#define MODULES_FRONTEND_WIDGETS_PROGRESS_ROW_H

#include <QWidget>

class QLabel;
class QProgressBar;
class QPushButton;

namespace modules::frontend::widgets {

/**
 * One line that says how some work goes. The bar and the button that cancels are only there while it lasts.
 */
class ProgressRow : public QWidget {
    Q_OBJECT

public:
    explicit ProgressRow(QWidget* parent = nullptr);

    void begin(const QString& text);
    void setText(const QString& text);
    // A total of 0 means that nobody knows how much there is: the bar moves, but it does not fill up
    void setProgress(qint64 done, qint64 total);
    void end(const QString& text);

    bool isActive() const { return m_active; }

signals:
    void cancelRequested();

private:
    void setActive(bool active);

    QLabel* m_text;
    QProgressBar* m_bar;
    QPushButton* m_cancel;
    bool m_active = false;
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::ProgressRow;

#endif // MODULES_FRONTEND_WIDGETS_PROGRESS_ROW_H
