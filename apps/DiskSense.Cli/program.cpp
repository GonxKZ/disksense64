#include "program.h"

#include <algorithm>

namespace cli {

static const char programName[] = "DiskSense.Cli";

static std::string programHelp() {
    const auto commands = allCommands();
    size_t width = 0;
    for (const auto& command : commands)
        width = std::max(width, command->describe().name.size());

    std::string list;
    std::string examples;
    for (const auto& command : commands) {
        Description description = command->describe();
        if (!description.examples.empty())
            examples += "  " + (programName + (' ' + description.examples.front())) + '\n';
        description.name.resize(width, ' ');
        list += "  " + description.name + "  " + description.summary + '\n';
    }
    return "DiskSense64 " DISKSENSE_VERSION " shows what takes up the space on a disk.\n\n"
           "Usage: DiskSense.Cli <command> [options]\n"
           "       DiskSense.Cli <command> --help\n"
           "       DiskSense.Cli --version\n\n"
           "Commands:\n" +
           list +
           "\nExit codes:\n"
           "  0  it has done what you asked\n"
           "  1  it could not do it\n"
           "  2  the arguments are wrong, and it has not done anything\n"
           "  3  it has finished, but could not read everything\n\n"
           "Examples:\n" +
           examples;
}

static ExitCode runCommand(Command& command, std::vector<std::string> arguments, const Context& context) {
    const Description description = command.describe();
    const std::string name = programName + (' ' + description.name);
    std::vector<std::string> examples = description.examples;
    for (auto& example : examples)
        example = programName + (' ' + example);

    Options options(name, description.summary + ".\n\n" + description.notes, examples);
    command.define(options);
    options.flag("--json", context.console.json, "Write one JSON document to the standard output");
    options.flag("--quiet", context.console.quiet, "Write only what you ask for and the errors");
    try {
        if (!options.parse(std::move(arguments))) {
            context.console.document() << options.help();
            return ExitCode::Done;
        }
        return command.run(context);
    } catch (const Misuse& error) {
        throw Misuse(description.name + ": " + error.what() + ". Run \"" + name + " --help\" to see how to use it");
    }
}

static ExitCode execute(std::vector<std::string> arguments, const Context& context) {
    if (arguments.size() > 1 && arguments.front() == "help") // "help scan" is "scan --help"
        arguments = {arguments[1], "--help"};
    const std::string name = arguments.empty() ? "--help" : arguments.front();

    if (name == "--help" || name == "-h" || name == "help") {
        context.console.document() << programHelp();
        return ExitCode::Done;
    }
    if (name == "--version") {
        context.console.print("DiskSense64 " DISKSENSE_VERSION);
        return ExitCode::Done;
    }
    for (const auto& command : allCommands()) {
        if (command->describe().name == name)
            return runCommand(*command, {arguments.begin() + 1, arguments.end()}, context);
    }
    throw Misuse("There is no command \"" + name + "\". Run \"" + programName +
                 " --help\" to see the ones that there are");
}

ExitCode run(const std::vector<std::string>& arguments, const Environment& environment) {
    Console console(environment.out, environment.err, environment.attended);
    try {
        const ExitCode code = execute(arguments, {console, environment.openIndex});
        console.finish();
        return code;
    } catch (const Misuse& error) {
        console.error(error.what());
        return ExitCode::Misused;
    } catch (const std::exception& error) {
        console.error(error.what());
        return ExitCode::Failed;
    }
}

} // namespace cli
