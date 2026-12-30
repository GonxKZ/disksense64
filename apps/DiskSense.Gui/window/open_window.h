#ifndef WINDOW_OPEN_WINDOW_H
#define WINDOW_OPEN_WINDOW_H

#include <memory>

class I18nManager;
class MainWindow;
struct Services;

// Shows the window in the language of the settings, and the welcome over it unless they say otherwise. The language has
// to last as long as the window.
std::unique_ptr<MainWindow> openWindow(Services& services, I18nManager& language);

#endif // WINDOW_OPEN_WINDOW_H
