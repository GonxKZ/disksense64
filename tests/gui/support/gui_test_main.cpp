// The widgets need a QApplication, with the same names as the program so that they read the same settings
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <QApplication>
#include <QLocale>

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setApplicationName("DiskSense64");
    QApplication::setOrganizationName("DiskSense");
    // The numbers as the program writes them in English, whatever the language of this computer is
    QLocale::setDefault(QLocale("en"));
    return doctest::Context(argc, argv).run();
}
