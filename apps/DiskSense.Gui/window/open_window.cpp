#include "window/open_window.h"

#include "platform/i18n.h"
#include "services/services.h"
#include "window/mainwindow.h"

std::unique_ptr<MainWindow> openWindow(Services& services, I18nManager& language) {
    // The window only asks for its texts when it is created
    language.loadLanguage(services.preferences.language());
    auto window = std::make_unique<MainWindow>(services);
    window->show();
    if (services.preferences.showsWelcome())
        window->openDialog("welcome");
    return window;
}
