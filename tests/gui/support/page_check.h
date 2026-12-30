#ifndef TESTS_GUI_SUPPORT_PAGE_CHECK_H
#define TESTS_GUI_SUPPORT_PAGE_CHECK_H

#include <functional>
#include <string>

#include <QStringList>
#include <QWidget>

#include "tests/gui/support/gui_support.h"

namespace test_support {

// What the check cannot find out by itself
struct PageFacts {
    // The texts that have no translation, such as the name of a file. What a table shows is always data
    QStringList data = {};
    // The names of the fields that nobody reads until a button is pressed. The test of the page has to prove that
    // each one changes something
    QStringList readLater = {};
};

struct PageReport {
    int controls = 0;     // How many it has gone through, to notice if it misses any
    std::string problems; // One in each line. Empty if all is well
};

// Goes through a tab or a dialog as somebody who uses the keyboard, a screen reader or another language would. There
// is a problem for each control
//
//   - that has no name: its own text, that of the label next to it (QLabel::setBuddy) or setAccessibleName(),
//   - that the tabulator does not reach, or that keeps it,
//   - that does nothing: no signal of it is connected. If it is off, its tooltip has to say why,
//
// and for each text that is not translated: those that do not come from tr() and those that have no Spanish. In a panel
// of results, each line is a text.
//
// create() has to create the page, because the texts are looked at from the beginning. Meanwhile, the dates and the
// numbers are written as in Spanish.
PageReport checkPage(const std::function<QWidget*()>& create, const PageFacts& facts = {});

// The same for the tab or the dialog of the program with this name. use() does with it what a person would, so that
// the texts that come out later are looked at too.
using UsePage = std::function<void(Scene& scene, QWidget& page)>;
PageReport checkTab(const char* name, const UsePage& use = {}, const PageFacts& facts = {});
PageReport checkDialog(const char* name, const UsePage& use = {}, const PageFacts& facts = {});

} // namespace test_support

#endif // TESTS_GUI_SUPPORT_PAGE_CHECK_H
