#ifndef TESTS_CLI_SUPPORT_CLI_H
#define TESTS_CLI_SUPPORT_CLI_H

#include <filesystem>
#include <string>
#include <vector>

#include "tests/support/test_support.h"

namespace test_support {

struct CliResult {
    int exitCode;
    std::string output;
    std::string errors;
};

// Runs DiskSense.Cli with these arguments. The input is what a person would type while it runs.
CliResult runCli(const std::vector<std::string>& arguments, const std::string& input = "");

// Runs a line in the shell, as a person types it
CliResult runShell(const std::string& line, const std::string& input = "");

// The arguments of the program and what it has to answer. The texts are part of what it writes in each output, and an
// empty one means that it cannot write anything there.
struct Expectation {
    std::vector<std::string> arguments;
    int exitCode;
    std::string output;
    std::string errors;
};

// Runs each one and checks its answer. None of them can change a file of the current folder.
void check(const std::vector<Expectation>& expectations);

// A folder with something for each command, which is the current one while this object exists:
//
//   a/one.bin, a/two.bin        5000 bytes each, the same in both
//   a/old.tmp, a/sub/today.log  2 bytes each
//   a/with "quotes".txt         2 bytes
//   b/alone.txt                 2 bytes
class Playground {
public:
    Playground();
    ~Playground();
    Playground(const Playground&) = delete;
    Playground& operator=(const Playground&) = delete;

private:
    TemporaryFolder m_folder;
    std::filesystem::path m_previous = std::filesystem::current_path();
};

} // namespace test_support

#endif // TESTS_CLI_SUPPORT_CLI_H
