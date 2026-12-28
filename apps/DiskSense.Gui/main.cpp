#include <QApplication>
#include <QCommandLineParser>
#include "window/mainwindow.h"
#include "platform/i18n.h"
#include "theme/theme.h"
#include "dialogs/welcome/welcome_dialog.h"
#include <QSettings>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    
    // Set application properties
    app.setApplicationName("DiskSense64");
    app.setApplicationVersion(DISKSENSE_VERSION);
    app.setOrganizationName("DiskSense");

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    app.setStyleSheet(darkTheme());

    // Load i18n (loads saved language and installs translator)
    I18nManager i18n;
    
    MainWindow window;

    // Onboarding al inicio
    QSettings s;
    bool showOnboarding = s.value("onboarding/showOnStartup", true).toBool();
    bool completed = s.value("onboarding/completed", false).toBool();
    if (showOnboarding || !completed) {
        WelcomeDialog wizard(&window);
        QObject::connect(&wizard, &WelcomeDialog::startScanRequested, &window, &MainWindow::onDashboardScanRequested);
        wizard.exec();
    }

    window.show();
    
    return app.exec();
}
