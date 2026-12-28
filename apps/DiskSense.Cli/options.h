#ifndef APPS_DISKSENSE_CLI_OPTIONS_H
#define APPS_DISKSENSE_CLI_OPTIONS_H

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace CLI {
class App;
}

namespace cli {

// The arguments are wrong. The text says which one and why
struct Misuse : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// What a command understands. Each call ties an argument or an option to the variable that gets its value; if it does
// not appear, the variable keeps the one that it has. The help is written from here too.
//
// Everything is strict: an option that does not exist, a value that does not fit or an argument too many stop the
// program before the command starts.
class Options {
public:
    // "command" is what people type to run it, such as "DiskSense.Cli scan"
    Options(const std::string& command, const std::string& description, const std::vector<std::string>& examples);
    ~Options();
    Options(const Options&) = delete;
    Options& operator=(const Options&) = delete;

    // <folder>. Arguments go without their name and are read in the order in which they are defined
    void argument(const std::string& name, std::string& value, const std::string& description);
    void optionalArgument(const std::string& name, std::string& value, const std::string& description);
    // <format>, one of these words
    void argument(const std::string& name, const std::vector<std::string>& words, std::string& value,
                  const std::string& description);

    // --json
    void flag(const std::string& name, bool& value, const std::string& description);
    // --simulate=0, --simulate=false, --simulate=1, --simulate=true or just --simulate
    void yesNo(const std::string& name, bool& value, const std::string& description);
    // --min-size=<bytes>, a whole number between two limits
    void number(const std::string& name, const std::string& unit, uint64_t& value, uint64_t low, uint64_t high,
                const std::string& description);
    // --action=simulate|delete, one of these words
    void choice(const std::string& name, const std::vector<std::string>& words, std::string& value,
                const std::string& description);
    // --undo-quarantine=<folder>
    void text(const std::string& name, const std::string& meaning, std::string& value, const std::string& description);
    // --quarantine=<folder> or just --quarantine, which leaves an empty text
    void optionalText(const std::string& name, const std::string& meaning, std::optional<std::string>& value,
                      const std::string& description);

    // For what the others do not cover. Whoever uses it has to include CLI11.hpp
    CLI::App& app() { return *m_app; }

    // Gives each variable its value, or throws Misuse. It returns false if what has been asked for is the help
    bool parse(std::vector<std::string> arguments);
    std::string help() const;

private:
    std::unique_ptr<CLI::App> m_app;
    std::string m_usage;
};

} // namespace cli

#endif // APPS_DISKSENSE_CLI_OPTIONS_H
