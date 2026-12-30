#include <limits>

#include "apps/DiskSense.Cli/command.h"

namespace {

const char guide[] = "docs/guia/duplicados.md";

class Dedupe : public cli::Command {
public:
    cli::Description describe() const override {
        return {.name = "dedupe",
                .summary = "Look for files with the same content (not finished)",
                .notes = "In this version it always ends with an error: docs/guia/duplicados.md explains what is "
                         "missing.",
                .examples = {}};
    }

    void define(cli::Options& options) override {
        options.argument("folder", m_folder, "The folder to look into");
        options.number("--min-size", "bytes", m_minSize, 0, std::numeric_limits<uint64_t>::max(),
                       "Leave out the files that are smaller");
        options.choice("--action", {"simulate", "hardlink", "move", "delete"}, m_action,
                       "What to do with the copies. This version can only simulate");
    }

    cli::ExitCode run(const cli::Context&) override {
        if (m_action != "simulate")
            throw cli::offInThisVersion("dedupe --action=" + m_action, guide);
        cli::checkFolder(m_folder);
        throw std::runtime_error(
            std::string("The search for duplicates is not finished: this version finds none, even if there are. See ") +
            guide);
    }

private:
    std::string m_folder;
    uint64_t m_minSize = 1024;
    std::string m_action = "simulate";
};

const cli::Registered<Dedupe> registered;

} // namespace
