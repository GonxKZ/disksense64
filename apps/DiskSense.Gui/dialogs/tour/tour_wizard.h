#ifndef TOUR_TOUR_WIZARD_H
#define TOUR_TOUR_WIZARD_H

#include <QWizard>

// What each tab is for
class TourWizard : public QWizard {
    Q_OBJECT

public:
    explicit TourWizard(QWidget* parent = nullptr);

private:
    void addTextPage(const QString& title, const QString& text);
};

#endif // TOUR_TOUR_WIZARD_H
