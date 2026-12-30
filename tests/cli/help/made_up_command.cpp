#include "apps/DiskSense.Cli/command.h"

// Nobody mentions this command anywhere else. With the file, the program has it.
namespace {

class MadeUp : public cli::Command {
public:
    cli::Description describe() const override {
        return {.name = "made-up", .summary = "Repeat a word", .notes = "", .examples = {"made-up word"}};
    }

    void define(cli::Options& options) override { options.argument("word", m_word, "The word to repeat"); }

    cli::ExitCode run(const cli::Context& context) override {
        if (m_word == "fail")
            throw std::runtime_error("The word is fail");
        context.console.print(m_word + ' ' + m_word);
        return cli::ExitCode::Incomplete;
    }

private:
    std::string m_word;
};

const cli::Registered<MadeUp> registered;

} // namespace
