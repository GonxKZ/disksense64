#include <doctest/doctest.h>

#include <QAction>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>

#include "tests/gui/support/gui_support.h"
#include "tests/support/test_support.h"
#include "ui/mainwindow.h"

static QAction* menuAction(MainWindow& window, const QString& text) {
    for (QAction* action : window.findChildren<QAction*>()) {
        if (action->text() == text)
            return action;
    }
    return nullptr;
}

TEST_CASE("two folders scanned one after the other are both exported") {
    test_support::TemporaryFolder folder;
    for (int i = 0; i < 40; ++i)
        test_support::writeFile(folder.path() / "first" / (std::to_string(i) + ".txt"), std::string(200 + i, 'a'));
    for (int i = 0; i < 3; ++i)
        test_support::writeFile(folder.path() / "second" / (std::to_string(i) + ".txt"), std::string(5000, 'b'));
    MainWindow window;

    test_support::scanFolder(window, folder.path() / "first");
    test_support::scanFolder(window, folder.path() / "second");
    test_support::answerFileDialog(folder.path() / "files.json");
    menuAction(window, "&Export Results...")->trigger();

    const auto json = QByteArray::fromStdString(test_support::readFile(folder.path() / "files.json"));
    CHECK(QJsonDocument::fromJson(json).array().size() == 43);
}
