#ifndef APPS_DISKSENSE_CLI_PROGRAM_H
#define APPS_DISKSENSE_CLI_PROGRAM_H

#include "command.h"

namespace cli {

// Everything that the program takes from the system, so that a test can put its own
struct Environment {
    std::ostream& out;
    std::ostream& err;
    bool attended; // whether a person is looking at err
    std::function<std::unique_ptr<LSMIndex>()> openIndex;
};

// Runs the program with these arguments, without its own name
ExitCode run(const std::vector<std::string>& arguments, const Environment& environment);

} // namespace cli

#endif // APPS_DISKSENSE_CLI_PROGRAM_H
