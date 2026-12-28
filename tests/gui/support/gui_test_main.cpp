// The widgets need a QApplication, with the same names as the program so that they read the same settings
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <QApplication>

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setApplicationName("DiskSense64");
    QApplication::setOrganizationName("DiskSense");
    return doctest::Context(argc, argv).run();
}
