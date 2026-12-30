#include <doctest/doctest.h>

#include <stdexcept>
#include <thread>

#include "services/follow_task.h"
#include "tests/gui/support/gui_support.h"

using namespace std::chrono_literals;

namespace {

// A page with the least that a task needs: a button that begins it and the line that says how it goes
struct Page : QWidget {
    std::string text() const { return test_support::progress(*this); }

    void waitForTheEnd() const {
        test_support::waitUntil([&] { return starter->isEnabled(); });
    }

    QPushButton* starter = new QPushButton("Begin", this);
    ProgressRow* row = new ProgressRow(this);
    BackgroundTasks tasks;
};

} // namespace

TEST_CASE("the line says how the task goes and how it ends, and it cannot be started twice") {
    Page page;
    std::atomic<bool> goOn = false;
    Task* task = page.tasks.run(
        &page,
        [&goOn](TaskControl&) {
            while (!goOn)
                std::this_thread::sleep_for(1ms);
            return 0;
        },
        [](int) {});

    followTask(task, page.row, page.starter, "Reading");

    CHECK(page.text() == "Reading");
    CHECK(page.row->isActive());
    CHECK_FALSE(page.starter->isEnabled());
    goOn = true;
    page.waitForTheEnd();
    CHECK(page.text() == "Finished");
    CHECK_FALSE(page.row->isActive());
}

TEST_CASE("the button of the line cancels the task") {
    Page page;
    Task* task = page.tasks.run(
        &page,
        [](TaskControl& control) {
            while (!control.cancelled())
                std::this_thread::sleep_for(1ms);
            return 0;
        },
        [](int) {});
    followTask(task, page.row, page.starter, "Reading");

    test_support::button(page, "Cancel")->click();

    CHECK(page.text() == "Cancelling...");
    page.waitForTheEnd();
    CHECK(page.text() == "Cancelled");
}

TEST_CASE("if the task fails, the line says why") {
    Page page;
    Task* task =
        page.tasks.run(&page, [](TaskControl&) -> int { throw std::runtime_error("the disk is full"); }, [](int) {});

    followTask(task, page.row, page.starter, "Reading");

    page.waitForTheEnd();
    CHECK(page.text() == "It has failed: the disk is full");
}

TEST_CASE("what is said when the result is shown stays there") {
    Page page;
    Task* task = page.tasks.run(
        &page, [](TaskControl&) { return 7; }, [&](int files) { page.row->end(QString("%1 files").arg(files)); });

    followTask(task, page.row, page.starter, "Reading");

    page.waitForTheEnd();
    CHECK(page.text() == "7 files");
}
