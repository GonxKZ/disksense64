#include <chrono>
#include <filesystem>

#include "apps/DiskSense.Cli/command.h"
#include "core/report/json_writer.h"
#include "core/scan/scanner.h"

namespace {

class Scan : public cli::Command {
public:
    cli::Description describe() const override {
        return {.name = "scan",
                .summary = "Count the files of a folder and add up their sizes",
                .notes = "It goes into every folder that there is inside, and does not change any file.",
                .examples = {"scan ~/Downloads", "scan ~/Downloads --json"}};
    }

    void define(cli::Options& options) override { options.argument("folder", m_folder, "The folder to look into"); }

    cli::ExitCode run(const cli::Context& context) override {
        cli::checkFolder(m_folder);
        // The index is for any later run, which can start in another folder
        const std::string folder = std::filesystem::canonical(m_folder).string();
        const auto index = context.openIndex();

        const auto start = std::chrono::steady_clock::now();
        uint64_t files = 0;
        uint64_t bytes = 0;
        Scanner().scanVolume(folder, {}, [&](const ScanEvent& event) {
            index->put(event.fileEntry);
            bytes += event.fileEntry.sizeLogical;
            if (++files % 1000 == 0)
                context.console.progress("Processed " + std::to_string(files) + " files...");
        });
        index->flush();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();

        if (context.console.json) {
            report::JsonWriter json(context.console.document());
            json.beginObject();
            json.path("folder", folder);
            json.field("files", files);
            json.field("bytes", bytes);
            json.field("milliseconds", milliseconds);
            json.endObject();
        }
        context.console.say("Scan completed! Processed " + std::to_string(files) + " files (" + std::to_string(bytes) +
                            " bytes) in " + std::to_string(milliseconds) + " ms.");
        return cli::ExitCode::Done;
    }

private:
    std::string m_folder;
};

const cli::Registered<Scan> registered;

} // namespace
