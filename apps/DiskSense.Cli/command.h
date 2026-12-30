#ifndef APPS_DISKSENSE_CLI_COMMAND_H
#define APPS_DISKSENSE_CLI_COMMAND_H

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "console.h"
#include "core/index/lsm_index.h"
#include "options.h"

namespace cli {

// What the program answers to whoever runs it. Scripts can rely on these, so they do not change
enum class ExitCode {
    Done = 0,
    Failed = 1,     // it could not do it
    Misused = 2,    // the arguments are wrong, and nothing has been done
    Incomplete = 3, // it has ended, but there were parts that it could not read
};

struct Description {
    std::string name;                  // as it is typed
    std::string summary;               // one line, for the list of commands
    std::string notes;                 // what else to know before using it
    std::vector<std::string> examples; // as they are typed, but without the name of the program. All of them work
};

// What a command needs from outside
struct Context {
    Console& console;
    std::function<std::unique_ptr<LSMIndex>()> openIndex;
};

// A command of the console. Each one has its own file in commands/, and with that file it is already in the program and
// in its help:
//
//   namespace {
//   class Scan : public cli::Command { ... };
//   const cli::Registered<Scan> registered;
//   } // namespace
class Command {
public:
    virtual ~Command() = default;

    virtual Description describe() const = 0;
    virtual void define(Options& options) = 0;
    // To fail, it throws an exception with a message for people
    virtual ExitCode run(const Context& context) = 0;
};

// Every command, by name
std::vector<std::unique_ptr<Command>> allCommands();

class Registration {
public:
    using Create = std::unique_ptr<Command> (*)();
    explicit Registration(Create create) noexcept;

private:
    friend std::vector<std::unique_ptr<Command>> allCommands();

    Create m_create;
    const Registration* m_next;
};

template <typename T> class Registered : private Registration {
public:
    Registered() noexcept
        : Registration([]() -> std::unique_ptr<Command> { return std::make_unique<T>(); }) {}
};

// Fails if it is not a folder that can be read. Without this, a mistake in the name looks like an empty folder
void checkFolder(const std::string& folder);

// To throw when somebody asks for what does not work without losing files yet. The guide explains what is missing
std::runtime_error offInThisVersion(const std::string& what, const std::string& guide);

} // namespace cli

#endif // APPS_DISKSENSE_CLI_COMMAND_H
