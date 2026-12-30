#include "apps/DiskSense.Cli/command.h"
#include "core/report/file_list.h"
#include "core/report/output_file.h"

namespace {

class Export : public cli::Command {
public:
    cli::Description describe() const override {
        return {.name = "export",
                .summary = "Write the files of the saved scans as JSON or CSV",
                .notes = "docs/guia/indice.md explains which scans are saved. If the file already exists, the new one "
                         "takes its place when it is whole. With \"-\" in place of the file, the list goes to the "
                         "standard output.",
                .examples = {"export csv files.csv", "export json -"}};
    }

    void define(cli::Options& options) override {
        options.argument("format", {"json", "csv"}, m_format, "How to write the list");
        options.argument("file", m_file, "Where to write it");
    }

    cli::ExitCode run(const cli::Context& context) override {
        const bool toOutput = m_file == "-";
        if (toOutput && context.console.json)
            throw cli::Misuse("--json and \"-\" cannot go together, because both use the standard output");

        const std::vector<FileEntry> files = context.openIndex()->all();
        if (files.empty())
            throw std::runtime_error("Nothing to export: there is no saved scan. See docs/guia/indice.md");

        if (toOutput) {
            write(files, context.console.document());
            context.console.checkOutput();
        } else {
            report::OutputFile file(m_file);
            write(files, file.stream());
            if (const std::error_code error = file.commit())
                throw std::runtime_error("The file " + m_file + " could not be written: " + error.message());
        }

        if (context.console.json) {
            report::JsonWriter json(context.console.document());
            json.beginObject();
            json.path("path", m_file);
            json.field("format", m_format);
            json.field("files", files.size());
            json.endObject();
        }
        context.console.say("Exported " + std::to_string(files.size()) + " entries to " +
                            (toOutput ? "the standard output" : m_file));
        return cli::ExitCode::Done;
    }

private:
    void write(const std::vector<FileEntry>& files, std::ostream& out) const {
        report::FileList list(out, m_format == "json" ? report::Format::Json : report::Format::Csv);
        for (const auto& file : files)
            list.add(file);
        list.finish();
    }

    std::string m_format;
    std::string m_file;
};

const cli::Registered<Export> registered;

} // namespace
