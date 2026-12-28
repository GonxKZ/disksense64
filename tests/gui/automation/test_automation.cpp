#include <doctest/doctest.h>

#include <QDateTime>
#include <QTableWidget>

#include "platform/util/paths.h"
#include "tests/gui/support/gui_support.h"

namespace fs = std::filesystem;

static QTableWidget* taskTable(MainWindow& window) {
    for (auto* table : window.findChildren<QTableWidget*>()) {
        if (table->columnCount() == 3 && table->horizontalHeaderItem(2)->text() == "Next Run")
            return table;
    }
    FAIL("there is no table of tasks");
    return nullptr;
}

TEST_CASE("the report of a scheduled task is saved in the data folder") {
    const auto reports = platform::data_folder() / "scheduled_exports";
    MainWindow window;
    QTableWidget* tasks = taskTable(window);
    tasks->insertRow(0);
    tasks->setItem(0, 0, new QTableWidgetItem("/some/folder"));
    tasks->setItem(0, 1, new QTableWidgetItem("60"));
    tasks->setItem(0, 2, new QTableWidgetItem(QDateTime::currentDateTime().addSecs(-60).toString()));

    QMetaObject::invokeMethod(&window, "onSchedulerTimeout");

    REQUIRE(fs::is_directory(reports));
    CHECK(std::distance(fs::directory_iterator(reports), fs::directory_iterator()) == 1);
}
