#ifndef WINDOW_REGISTRY_H
#define WINDOW_REGISTRY_H

#include <algorithm>
#include <utility>
#include <vector>

#include <QString>

class QDialog;
class QWidget;
class WindowFrame;
struct Services;

// What the window has to know of a tab. The texts are functions because the language is chosen later, when the
// program begins.
struct TabEntry {
    const char* name; // The one of its folder
    int position;     // From left to right
    QString (*title)();
    QWidget* (*create)(Services& services, WindowFrame& window);
};

// What the window has to know of a dialog
struct DialogEntry {
    enum class Menu { None, File, Tools, Help };

    const char* name;               // The one of its folder
    Menu menu;                      // With None it has no entry: only other parts of the program open it
    int position = 0;               // In its menu, from top to bottom
    QString (*text)() = nullptr;    // What its entry says
    const char* shortcut = nullptr; // Such as "Ctrl+E"
    // Why it cannot be opened. With a reason the entry is off and has it as a tooltip, and there is no need to create
    // the dialog
    QString (*offReason)() = nullptr;
    QDialog* (*create)(Services& services, WindowFrame& window, QWidget* parent) = nullptr;
};

// The tabs and the dialogs that this program has. Each one adds itself, with a line in the .cpp of its folder:
//
//     static const Registered<TabEntry> registered({"trends", 110, title, create});
//
// It does nothing that can fail, because it happens before main() and nobody could catch it.
template <typename Entry> class Registered {
public:
    explicit Registered(const Entry& entry) noexcept
        : m_entry(entry)
        , m_next(std::exchange(s_first, this)) {}

    // By their position
    static std::vector<Entry> all() {
        std::vector<Entry> entries;
        for (const Registered* registered = s_first; registered; registered = registered->m_next)
            entries.push_back(registered->m_entry);
        std::sort(entries.begin(), entries.end(),
                  [](const Entry& a, const Entry& b) { return a.position < b.position; });
        return entries;
    }

private:
    inline static const Registered* s_first = nullptr;

    const Entry m_entry;
    const Registered* const m_next;
};

#endif // WINDOW_REGISTRY_H
