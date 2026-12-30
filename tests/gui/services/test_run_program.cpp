#include <doctest/doctest.h>

#include "services/run_program.h"
#include "tests/gui/support/gui_support.h"

TEST_CASE("it gives back what the program writes and how it ends") {
    TaskControl control;

    const ProgramResult result =
        runProgram("sh", {"-c", "echo \"$1\"; echo 'no such thing' >&2; exit 3", "sh", "it's <b>"}, control);

    CHECK(result.exitCode == 3);
    CHECK(result.output == "it's <b>\n");
    CHECK(result.error == "no such thing");
}

TEST_CASE("more output than what fits in a pipe arrives whole") {
    TaskControl control;

    CHECK(runProgram("sh", {"-c", "head -c 5000000 /dev/zero"}, control).output.size() == 5000000);
}

TEST_CASE("a program that asks for something does not wait for an answer") {
    TaskControl control;

    CHECK(runProgram("sh", {"-c", "read answer || echo nobody"}, control).output == "nobody\n");
}

TEST_CASE("a program that is not there, or that crashes, is an error") {
    TaskControl control;

    const ProgramResult missing = runProgram("no-program-has-this-name", {}, control);
    CHECK(missing.exitCode == -1);
    CHECK_FALSE(missing.error.isEmpty());

    const ProgramResult crashed = runProgram("sh", {"-c", "kill -SEGV $$"}, control);
    CHECK(crashed.exitCode == -1);
    CHECK_FALSE(crashed.error.isEmpty());
}

TEST_CASE("if the task is cancelled, the program is stopped") {
    BackgroundTasks tasks;
    QObject owner;
    bool hasEnded = false;
    Task* task = tasks.run(
        &owner, [](TaskControl& control) { return runProgram("sleep", {"600"}, control).exitCode; }, [](int) {});
    QObject::connect(task, &Task::ended, &owner, [&] { hasEnded = true; });

    task->cancel();

    test_support::waitUntil([&] { return hasEnded; });
}
