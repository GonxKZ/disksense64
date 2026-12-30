#ifndef EXPORT_EXPORT_DIALOG_H
#define EXPORT_EXPORT_DIALOG_H

#include <QFileDialog>

class WindowFrame;
struct Services;

// Asks where to write what the index has, and writes it once the dialog has been closed
class ExportDialog : public QFileDialog {
    Q_OBJECT

public:
    ExportDialog(Services& services, WindowFrame& window, QWidget* parent);

private:
    void write(const QString& destination);

    Services& m_services;
    WindowFrame& m_window;
};

#endif // EXPORT_EXPORT_DIALOG_H
