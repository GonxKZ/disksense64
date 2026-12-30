#ifndef WINDOW_SAFETY_BANNER_H
#define WINDOW_SAFETY_BANNER_H

#include <QLabel>

// Says whether the program can delete files for good
class SafetyBanner : public QLabel {
    Q_OBJECT

public:
    explicit SafetyBanner(QWidget* parent = nullptr);
};

#endif // WINDOW_SAFETY_BANNER_H
