#ifndef WINDOW_WINDOW_FRAME_H
#define WINDOW_WINDOW_FRAME_H

#include <QString>

// What a tab or a dialog can ask of the window that holds it. The others are known by the name of their folder.
class WindowFrame {
public:
    virtual ~WindowFrame() = default;

    virtual void showTab(const QString& name) = 0;

    // Nothing happens if the dialog says that it is off
    virtual void openDialog(const QString& name) = 0;

    // Scans the folder. Whoever asks for the scan here does not show how it goes: the tab of duplicates does
    virtual void scan(const QString& folder) = 0;

    // Writes it in the line at the bottom of the window
    virtual void showMessage(const QString& text) = 0;
};

#endif // WINDOW_WINDOW_FRAME_H
