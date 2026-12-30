#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <atomic>
#include <iostream>

#include <QApplication>
#include <QLocale>

static std::atomic<int> warnings = 0;

// When a connection or a layout is wrong, Qt only writes a warning and goes on
static void countWarnings(QtMsgType type, const QMessageLogContext&, const QString& text) {
    // The platform without a screen says this of every window that has a minimum size
    if (text == "This plugin does not support propagateSizeHints()")
        return;
    std::cerr << text.toStdString() << std::endl;
    if (type != QtDebugMsg && type != QtInfoMsg)
        ++warnings;
}

// The widgets need a QApplication, with the names of the program
int main(int argc, char** argv) {
    qInstallMessageHandler(countWarnings);
    QApplication application(argc, argv);
    QApplication::setApplicationName("DiskSense64");
    QApplication::setOrganizationName("DiskSense");
    // The numbers as the program writes them in English, whatever the language of this computer is
    QLocale::setDefault(QLocale("en"));

    const int result = doctest::Context(argc, argv).run();
    if (warnings > 0)
        std::cerr << "Qt has given " << warnings << " warnings" << std::endl;
    return result != 0 || warnings > 0 ? 1 : 0;
}
