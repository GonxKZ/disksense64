#ifndef MODULES_FRONTEND_WIDGETS_RESULTS_DISPLAY_H
#define MODULES_FRONTEND_WIDGETS_RESULTS_DISPLAY_H

#include <QStringList>
#include <QWidget>

class QPlainTextEdit;

namespace modules::frontend::widgets {

class ProgressRow;

/**
 * Standard log/progress pane shared across GUI workflows.
 */
class ResultsDisplay : public QWidget {
    Q_OBJECT

public:
    explicit ResultsDisplay(QWidget* parent = nullptr);

    // Each message is one line, also when it has the name of a file with a line break
    void addMessage(const QString& message);
    // It paints them all at once, so use it when there are many
    void addMessages(const QStringList& messages);
    void clear();

    ProgressRow* progress() const { return m_progress; }

private:
    ProgressRow* m_progress;
    QPlainTextEdit* m_messages;
};

} // namespace modules::frontend::widgets

using modules::frontend::widgets::ResultsDisplay;

#endif // MODULES_FRONTEND_WIDGETS_RESULTS_DISPLAY_H
