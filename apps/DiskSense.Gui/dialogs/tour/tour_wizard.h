#ifndef TOUR_TOUR_WIZARD_H
#define TOUR_TOUR_WIZARD_H

#include <QWizard>

class TourWizard : public QWizard {
    Q_OBJECT
public:
    explicit TourWizard(QWidget* parent=nullptr);
};

#endif // TOUR_TOUR_WIZARD_H

