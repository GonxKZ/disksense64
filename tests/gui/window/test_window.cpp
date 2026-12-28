#include <doctest/doctest.h>

#include <QApplication>

#include "window/mainwindow.h"

TEST_CASE("nothing of the window is left when it closes") {
    {
        MainWindow window;
    }

    for (const QWidget* widget : QApplication::allWidgets())
        FAIL_CHECK("there is still a " << widget->metaObject()->className());
}
