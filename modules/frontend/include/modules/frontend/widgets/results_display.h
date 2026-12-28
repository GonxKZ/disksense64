#ifndef MODULES_FRONTEND_WIDGETS_RESULTS_DISPLAY_H
#define MODULES_FRONTEND_WIDGETS_RESULTS_DISPLAY_H

#include <QWidget>
#include <memory>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QProgressBar;
class QString;

namespace modules::frontend::widgets {

/**
 * Standard log/progress pane shared across GUI workflows.
 */
class ResultsDisplay : public QWidget {
    Q_OBJECT

public:
    explicit ResultsDisplay(QWidget* parent = nullptr);
    ~ResultsDisplay() override;

    void addMessage(const QString& message);
    void clear();
    void setProgress(int value);
    void setProgressRange(int min, int max);
    void showProgress(bool show);

signals:
    void cancelRequested();

private:
    QPlainTextEdit* m_textDisplay;
    QProgressBar* m_progressBar;
    QLabel* m_statusLabel;
    QPushButton* m_cancelButton;
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::ResultsDisplay;

#endif // MODULES_FRONTEND_WIDGETS_RESULTS_DISPLAY_H
