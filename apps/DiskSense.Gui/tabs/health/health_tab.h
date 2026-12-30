#ifndef HEALTH_HEALTH_TAB_H
#define HEALTH_HEALTH_TAB_H

#include <QWidget>

#include "modules/frontend/widgets/results_display.h"

class QPushButton;
struct Services;

// What smartctl says about the disks of this computer
class HealthTab : public QWidget {
    Q_OBJECT

public:
    explicit HealthTab(Services& services);

private:
    void read();

    Services& m_services;
    QPushButton* m_read;
    ResultsDisplay* m_results;
};

#endif // HEALTH_HEALTH_TAB_H
