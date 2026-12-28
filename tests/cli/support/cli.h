#ifndef TESTS_CLI_SUPPORT_CLI_H
#define TESTS_CLI_SUPPORT_CLI_H

#include <string>
#include <vector>

namespace test_support {

struct CliResult {
    int exitCode;
    std::string output;
    std::string errors;
};

// Runs DiskSense.Cli with these arguments. The input is what a person would type while it runs.
CliResult runCli(const std::vector<std::string>& arguments, const std::string& input = "");

} // namespace test_support

#endif // TESTS_CLI_SUPPORT_CLI_H
