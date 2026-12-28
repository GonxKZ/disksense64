#include "apps/DiskSense.Cli/command.h"

namespace {

class SecureDelete : public cli::Command {
public:
    cli::Description describe() const override {
        return {.name = "secure-delete",
                .summary = "Overwrite a file and delete it (off in this version)",
                .notes = "docs/guia/limpieza.md explains why it is off.",
                .examples = {}};
    }

    void define(cli::Options& options) override {
        options.argument("file", m_file, "The file to delete");
        options.number("--passes", "times", m_passes, 1, 35, "How many times to overwrite it");
        options.yesNo("--verify", m_verify, "Whether to read it again to check what was written");
        options.choice("--pattern", {"random", "zero"}, m_pattern, "What to write on it");
    }

    cli::ExitCode run(const cli::Context&) override {
        throw cli::offInThisVersion("secure-delete", "docs/guia/limpieza.md");
    }

private:
    std::string m_file;
    uint64_t m_passes = 1;
    bool m_verify = false;
    std::string m_pattern = "random";
};

const cli::Registered<SecureDelete> registered;

} // namespace
