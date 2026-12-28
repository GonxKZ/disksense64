#include "tests/cli/support/cli.h"

#include <cstdlib>
#include <stdexcept>

#ifndef _WIN32
#include <sys/wait.h>
#endif

#include "tests/support/test_support.h"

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

CliResult runCli(const std::vector<std::string>& arguments, const std::string& input) {
    const TemporaryFolder folder;
    const auto typed = folder.path() / "typed";
    const auto output = folder.path() / "output";
    const auto errors = folder.path() / "errors";
    writeFile(typed, input);

    std::string command = shellQuoted(DISKSENSE_CLI);
    for (const auto& argument : arguments)
        command += ' ' + shellQuoted(argument);
    command +=
        " <" + shellQuoted(typed.string()) + " >" + shellQuoted(output.string()) + " 2>" + shellQuoted(errors.string());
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

} // namespace test_support
