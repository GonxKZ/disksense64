#include "command.h"

#include <algorithm>
#include <filesystem>

namespace cli {

// Null before any registration runs, whatever the order of the files
static constinit const Registration* first = nullptr;

Registration::Registration(Create create) noexcept
    : m_create(create)
    , m_next(first) {
    first = this;
}

std::vector<std::unique_ptr<Command>> allCommands() {
    std::vector<std::unique_ptr<Command>> commands;
    for (const Registration* registration = first; registration != nullptr; registration = registration->m_next)
        commands.push_back(registration->m_create());
    std::sort(commands.begin(), commands.end(),
              [](const auto& a, const auto& b) { return a->describe().name < b->describe().name; });
    return commands;
}

void checkFolder(const std::string& folder) {
    std::error_code error;
    const std::filesystem::directory_iterator iterator(folder, error);
    if (error)
        throw std::runtime_error("The folder " + folder + " cannot be read: " + error.message());
}

std::runtime_error offInThisVersion(const std::string& what, const std::string& guide) {
    return std::runtime_error(
        what + " is off in this version: it can overwrite or lose files that you did not choose. See " + guide);
}

} // namespace cli
