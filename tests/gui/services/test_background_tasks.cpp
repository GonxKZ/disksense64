#include <doctest/doctest.h>

#include <stdexcept>
#include <thread>

#include <QCoreApplication>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QThread>

#include "services/background_tasks.h"

using namespace std::chrono_literals;

// Work that lasts until somebody cancels it
static int waitToBeCancelled(TaskControl& control) {
    while (!control.cancelled())
        std::this_thread::sleep_for(1ms);
    return 1;
}

static Task::Outcome outcomeOf(QSignalSpy& ended) {
    REQUIRE((ended.count() == 1 || ended.wait(30000)));
    return ended.first().first().value<Task::Outcome>();
}

TEST_CASE("the work runs in another thread and its result is shown in this one") {
    BackgroundTasks tasks;
    QObject owner;
    QThread* worker = nullptr;
    QThread* shower = nullptr;
    int shown = 0;

    Task* task = tasks.run(
        &owner, [&worker](TaskControl&) { return worker = QThread::currentThread(), 42; },
        [&](int result) {
            shown = result;
            shower = QThread::currentThread();
        });
    QSignalSpy ended(task, &Task::ended);

    CHECK(outcomeOf(ended) == Task::Outcome::Done);
    CHECK(shown == 42);
    CHECK(worker != QThread::currentThread());
    CHECK(shower == QThread::currentThread());
}

TEST_CASE("a cancelled task stops and shows nothing") {
    BackgroundTasks tasks;
    QObject owner;
    bool shown = false;
    const QPointer<Task> task = tasks.run(&owner, waitToBeCancelled, [&](int) { shown = true; });
    QSignalSpy ended(task, &Task::ended);

    task->cancel();

    CHECK(outcomeOf(ended) == Task::Outcome::Cancelled);
    CHECK_FALSE(shown);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    CHECK(task.isNull());
}

TEST_CASE("a task whose work throws has failed, and says why") {
    BackgroundTasks tasks;
    QObject owner;
    bool shown = false;
    Task* task = tasks.run(
        &owner, [](TaskControl&) -> int { throw std::runtime_error("the disk is full"); }, [&](int) { shown = true; });
    QSignalSpy ended(task, &Task::ended);

    CHECK(outcomeOf(ended) == Task::Outcome::Failed);
    CHECK(ended.first().last().toString() == "the disk is full");
    CHECK_FALSE(shown);
}

TEST_CASE("without its owner, a task stops and shows nothing") {
    BackgroundTasks tasks;
    bool shown = false;
    auto owner = std::make_unique<QObject>();
    Task* task = tasks.run(owner.get(), waitToBeCancelled, [&](int) { shown = true; });
    QSignalSpy ended(task, &Task::ended);

    owner.reset();

    CHECK(outcomeOf(ended) == Task::Outcome::Cancelled);
    CHECK_FALSE(shown);
}

TEST_CASE("when the service goes, no work is left") {
    std::atomic<int> working = 0;
    QObject owner;
    {
        BackgroundTasks tasks;
        // More than the threads there are, so that some never begin
        for (int i = 0; i < 100; ++i) {
            tasks.run(
                &owner,
                [&working](TaskControl& control) {
                    ++working;
                    waitToBeCancelled(control);
                    return --working;
                },
                [](int) { FAIL_CHECK("there is nothing to show"); });
        }
        while (working == 0)
            std::this_thread::sleep_for(1ms);
    }
    CHECK(working == 0);
    QCoreApplication::processEvents();
}

TEST_CASE("the progress arrives now and then, and not at each step") {
    BackgroundTasks tasks;
    QObject owner;
    Task* task = tasks.run(
        &owner,
        [](TaskControl& control) {
            for (int i = 1; i <= 1000 && !control.cancelled(); ++i) {
                control.report(i, 1000);
                std::this_thread::sleep_for(1ms);
            }
            return 0;
        },
        [](int) {});
    QSignalSpy progress(task, &Task::progressed);
    QSignalSpy ended(task, &Task::ended);

    CHECK(outcomeOf(ended) == Task::Outcome::Done);
    REQUIRE(progress.count() > 1);
    CHECK(progress.count() < 100);
    CHECK(progress.last().at(0).toLongLong() > progress.first().at(0).toLongLong());
    CHECK(progress.last().at(1).toLongLong() == 1000);
}
