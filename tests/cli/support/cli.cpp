#include "tests/cli/support/cli.h"

#include <doctest/doctest.h>

#include <cstdlib>
#include <stdexcept>

#ifndef _WIN32
#include <sys/wait.h>
#endif

#include "platform/util/paths.h"

namespace test_support {

// Keeps a path with spaces or quotes as a single argument
static std::string shellQuoted(const std::string& argument) {
#ifdef _WIN32
    return '"' + argument + '"';
#else
    std::string result = "'";
    for (const char c : argument)
        result += c == '\'' ? std::string("'\\''") : std::string(1, c);
    return result + "'";
#endif
}

// cmake/run_isolated.cmake gives each test a folder for its data, next to the one for its temporary files. If a test
// takes away the variables that say so, the program goes to the home of whoever runs the tests.
static void checkDataFolder() {
#ifndef _WIN32 // where no variable changes it
    const std::string folder = platform::data_folder().string();
    if (!folder.starts_with(std::filesystem::temp_directory_path().parent_path().string()))
        throw std::runtime_error("the program would use " + folder + ", which does not belong to this test");
#endif
}

CliResult runShell(const std::string& line, const std::string& input) {
    checkDataFolder();
    const TemporaryFolder folder;
    const auto typed = folder.path() / "typed";
    const auto output = folder.path() / "output";
    const auto errors = folder.path() / "errors";
    writeFile(typed, input);

    const std::string command = "(" + line + ") <" + shellQuoted(typed.string()) + " >" + shellQuoted(output.string()) +
                                " 2>" + shellQuoted(errors.string());
    // NOLINTBEGIN(cert-env33-c): the shell is what a person uses, and it is the same call on every system
#ifdef _WIN32
    // cmd takes away the first and the last quote of the line
    const int exitCode = std::system(shellQuoted(command).c_str());
#else
    const int status = std::system(command.c_str());
    if (!WIFEXITED(status))
        throw std::runtime_error("the shell did not end normally");
    const int exitCode = WEXITSTATUS(status);
#endif
    // NOLINTEND(cert-env33-c)
    return {exitCode, readFile(output), readFile(errors)};
}

CliResult runCli(const std::vector<std::string>& arguments, const std::string& input) {
    std::string line = shellQuoted(DISKSENSE_CLI);
    for (const auto& argument : arguments)
        line += ' ' + shellQuoted(argument);
    return runShell(line, input);
}

static void checkText(const std::string& written, const std::string& expected) {
    if (expected.empty())
        CHECK(written == "");
    else
        CHECK(written == doctest::Contains(expected.c_str()));
}

void check(const std::vector<Expectation>& expectations) {
    const auto before = readTree(std::filesystem::current_path());
    for (const auto& [arguments, exitCode, output, errors] : expectations) {
        std::string line = "DiskSense.Cli";
        for (const auto& argument : arguments)
            line += ' ' + argument;
        CAPTURE(line);

        const CliResult result = runCli(arguments);

        CHECK(result.exitCode == exitCode);
        checkText(result.output, output);
        checkText(result.errors, errors);
        CHECK(readTree(std::filesystem::current_path()) == before);
    }
}

Playground::Playground() {
    const std::filesystem::path& folder = m_folder.path();
    writeFile(folder / "a" / "one.bin", std::string(5000, 'x'));
    writeFile(folder / "a" / "two.bin", std::string(5000, 'x'));
    writeFile(folder / "a" / "old.tmp", "x\n");
    writeFile(folder / "a" / "sub" / "today.log", "x\n");
#ifndef _WIN32 // which does not allow this name
    writeFile(folder / "a" / "with \"quotes\".txt", "x\n");
#endif
    writeFile(folder / "b" / "alone.txt", "x\n");
    std::filesystem::current_path(folder);
}

Playground::~Playground() {
    std::error_code ignored;
    std::filesystem::current_path(m_previous, ignored);
}

} // namespace test_support
