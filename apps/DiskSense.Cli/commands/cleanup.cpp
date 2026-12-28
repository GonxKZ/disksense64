#include "core/cleanup/cleanup.h"

#include <algorithm>

#include "apps/DiskSense.Cli/command.h"
#include "core/report/json_writer.h"

namespace {

const char guide[] = "docs/guia/limpieza.md";

// "tmp,.log" as {".tmp", ".log"}
std::vector<std::string> extensionsIn(const std::string& list) {
    std::vector<std::string> extensions;
    for (size_t start = 0; start <= list.size();) {
        const size_t end = std::min(list.find(',', start), list.size());
        std::string extension = list.substr(start, end - start);
        if (extension.starts_with('.'))
            extension.erase(0, 1);
        // It is compared with what the name has after its last dot, so none of these would ever find a file
        if (extension.empty() || extension.find_first_of("./\\*?") != std::string::npos)
            throw cli::Misuse("--extensions: \"" + list + "\" is not a list such as .tmp,.log");
        extensions.push_back('.' + extension);
        start = end + 1;
    }
    return extensions;
}

class Cleanup : public cli::Command {
public:
    cli::Description describe() const override {
        return {.name = "cleanup",
                .summary = "List temporary files, logs and empty folders",
                .notes = "It only lists them. Moving them to a quarantine folder, and taking them back, are off in "
                         "this version: docs/guia/limpieza.md explains why.",
                .examples = {"cleanup ~/Downloads", "cleanup ~/Downloads --older-than=30 --extensions=.tmp,.bak",
                             "cleanup ~/Downloads --remove-empty-dirs=0 --json"}};
    }

    void define(cli::Options& options) override {
        options.optionalArgument("folder", m_folder, "The folder to look into");
        options.number("--older-than", "days", m_olderThan, 0, 3650, "Leave out the files changed in the last days");
        options.text("--extensions", "list", m_extensions, "The files to look for");
        options.yesNo("--remove-empty-dirs", m_emptyFolders, "Whether to list the empty folders");
        options.yesNo("--simulate", m_simulate, "Only list. This version cannot do anything else");
        options.optionalText("--quarantine", "folder", m_quarantine, "Off in this version");
        options.text("--undo-quarantine", "folder", m_undo, "Off in this version");
    }

    cli::ExitCode run(const cli::Context& context) override {
        if (!m_undo.empty())
            throw cli::offInThisVersion("cleanup --undo-quarantine", guide);
        if (m_folder.empty())
            throw cli::Misuse("folder is required");
        if (!m_simulate || m_quarantine)
            throw cli::offInThisVersion(m_simulate ? "cleanup --quarantine" : "cleanup --simulate=0", guide);

        CleanupOptions options;
        options.olderThanDays = static_cast<int>(m_olderThan);
        options.extensions = extensionsIn(m_extensions);
        options.removeEmptyDirs = m_emptyFolders;
        cli::checkFolder(m_folder);
        const CleanupReport report = cleanup_analyze(m_folder, options);

        if (context.console.json)
            writeDocument(report, context.console.document());
        else
            printList(report, context.console);
        context.console.say("Simulation only. No changes were made.");
        return cli::ExitCode::Done;
    }

private:
    void writeDocument(const CleanupReport& report, std::ostream& out) const {
        report::JsonWriter json(out);
        json.beginObject();
        json.path("folder", m_folder);
        json.field("simulated", true);
        json.field("bytes", report.totalSize);
        json.key("candidates");
        json.beginArray();
        for (const auto& candidate : report.candidates) {
            json.beginObject();
            json.path("path", candidate.path);
            json.field("type", candidate.isDirectory ? "folder" : "file");
            json.field("size", candidate.sizeBytes);
            json.endObject();
        }
        json.endArray();
        json.endObject();
    }

    static void printList(const CleanupReport& report, cli::Console& console) {
        console.print("Residue candidates: " + std::to_string(report.candidates.size()));
        console.print("Total potential cleanup: " + std::to_string(report.totalSize) + " bytes");
        for (const auto& candidate : report.candidates)
            console.print((candidate.isDirectory ? "[DIR]  " : "[FILE] ") + candidate.path + " (" +
                          std::to_string(candidate.sizeBytes) + ")");
    }

    std::string m_folder;
    uint64_t m_olderThan = 0;
    std::string m_extensions = ".tmp,.log";
    bool m_emptyFolders = true;
    bool m_simulate = true;
    std::optional<std::string> m_quarantine;
    std::string m_undo;
};

const cli::Registered<Cleanup> registered;

} // namespace
