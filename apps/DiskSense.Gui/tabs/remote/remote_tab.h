#ifndef REMOTE_REMOTE_TAB_H
#define REMOTE_REMOTE_TAB_H

#include <QWidget>

#include "modules/frontend/widgets/results_display.h"

class QLineEdit;
class QPushButton;
struct Services;

// Counts the files of a folder of another computer
class RemoteTab : public QWidget {
    Q_OBJECT

public:
    explicit RemoteTab(Services& services);

private:
    void read();

    Services& m_services;
    QLineEdit* m_host;
    QLineEdit* m_path;
    QPushButton* m_read;
    ResultsDisplay* m_results;
};

#endif // REMOTE_REMOTE_TAB_H
