#include <QApplication>
#include <QCommandLineParser>
#include <QSettings>

#include "platform/i18n.h"
#include "platform/util/paths.h"
#include "services/services.h"
#include "theme/theme.h"
#include "window/mainwindow.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("DiskSense");
    QApplication::setApplicationName("DiskSense64");
    QApplication::setApplicationVersion(DISKSENSE_VERSION);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    app.setStyleSheet(darkTheme());

    Services services(platform::data_folder(), QSettings().fileName());
    I18nManager i18n;
    i18n.loadLanguage(services.preferences.language());

    MainWindow window(services);
    window.show();
    if (services.preferences.showsWelcome())
        window.openDialog("welcome");
    return QApplication::exec();
}
