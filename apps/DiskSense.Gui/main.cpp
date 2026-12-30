#include <QApplication>
#include <QCommandLineParser>
#include <QSettings>

#include "platform/i18n.h"
#include "platform/util/paths.h"
#include "services/services.h"
#include "theme/theme.h"
#include "window/mainwindow.h"
#include "window/open_window.h"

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
    I18nManager language;
    const auto window = openWindow(services, language);
    return QApplication::exec();
}
