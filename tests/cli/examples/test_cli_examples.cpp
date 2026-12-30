#include <doctest/doctest.h>

#include <regex>
#include <set>
#include <sstream>

#include "tests/cli/support/cli.h"

namespace fs = std::filesystem;
using test_support::readFile;
using test_support::runCli;
using test_support::runShell;

static fs::path guides() { return fs::path(REPOSITORY) / "docs" / "guia"; }

static std::string textOfTheGuides() {
    std::string text;
    for (const auto& page : fs::directory_iterator(guides()))
        text += readFile(page.path());
    return text;
}

static std::vector<std::string> linesOf(const std::string& text) {
    std::istringstream stream(text);
    std::vector<std::string> lines;
    for (std::string line; std::getline(stream, line);)
        lines.push_back(line);
    return lines;
}

// The lines that come after this title in the help, up to the next empty one, without their indentation
static std::vector<std::string> section(const std::string& help, const std::string& title) {
    std::vector<std::string> lines;
    bool inside = false;
    for (const auto& line : linesOf(help)) {
        if (inside && line.empty())
            break;
        if (inside)
            lines.push_back(line.substr(line.find_first_not_of(' ')));
        inside = inside || line == title;
    }
    return lines;
}

static std::vector<std::string> commands() {
    std::vector<std::string> names;
    for (const auto& line : section(runCli({"--help"}).output, "Commands:"))
        names.push_back(line.substr(0, line.find(' ')));
    return names;
}

// Whatever comes in "text" as an option: --json, --min-size...
static std::set<std::string> optionsIn(const std::string& text) {
    static const std::regex option("--[a-z][a-z-]*");
    return {std::sregex_token_iterator(text.begin(), text.end(), option), std::sregex_token_iterator()};
}

#ifndef _WIN32 // whose shell does not know "~", and where a link needs permissions
// The lines of the ```sh blocks of a document that run the console
static std::vector<std::string> commandLines(const fs::path& document) {
    std::vector<std::string> lines;
    bool inside = false;
    for (const auto& line : linesOf(readFile(document))) {
        if (line.starts_with("```"))
            inside = line == "```sh";
        else if (inside && line.find("DiskSense.Cli") != std::string::npos)
            lines.push_back(line.substr(0, line.find("  #")));
    }
    return lines;
}

TEST_CASE("every example of the help, the README and the guide works as it is") {
    const test_support::TemporaryFolder home;
    test_support::setVariable("HOME", home.path().string());
    for (const char* folder : {"Downloads", "Descargas"}) {
        test_support::writeFile(home.path() / folder / "letter.txt", "x");
        test_support::writeFile(home.path() / folder / "old.tmp", "x");
    }
    const fs::path program = DISKSENSE_CLI;
    const fs::path here = home.path() / "clone"; // where the README says that they are run
    fs::create_directories(here / "build" / "cli");
    fs::create_directory_symlink(program.parent_path(), here / "build" / "cli" / "bin");
    test_support::writeFile(here / "carta.txt", "x");
    const std::string start = "cd '" + here.string() + "' && PATH='" + program.parent_path().string() + "':$PATH && ";

    std::vector<std::string> examples = section(runCli({"--help"}).output, "Examples:");
    REQUIRE(examples.size() > 2);
    for (const auto& name : commands()) {
        for (const auto& example : section(runCli({name, "--help"}).output, "Examples:"))
            examples.push_back(example);
    }
    for (const auto& document : {fs::path(REPOSITORY) / "README.md", guides() / "linea-de-comandos.md"}) {
        const std::vector<std::string> lines = commandLines(document);
        CHECK(lines.size() > 2);
        examples.insert(examples.end(), lines.begin(), lines.end());
    }

    CHECK(runCli({"scan", (home.path() / "Downloads").string()}).exitCode == 0); // something to export, if it is saved
    static const std::regex guide("docs/guia/[a-z-]+\\.md");
    for (const auto& example : examples) {
        CAPTURE(example);
        const auto result = runShell(start + example);

        // What this version does not do yet has to say where that is explained
        std::smatch page;
        if (result.exitCode == 1 && std::regex_search(result.errors, page, guide))
            CHECK(fs::exists(fs::path(REPOSITORY) / page.str()));
        else
            CHECK(result.exitCode == 0);
    }
}
#endif

#ifndef _WIN32 // which does not have this name
TEST_CASE("the guides name every field that scan and cleanup write with --json") {
    const test_support::TemporaryFolder folder;
    const std::string odd = (folder.path() / "caf\xE9").string(); // it is not UTF-8, so there are more fields
    test_support::writeFile(fs::path(odd) / "old.tmp", "x");
    const std::string documents = runCli({"scan", odd, "--json"}).output + runCli({"cleanup", odd, "--json"}).output;

    static const std::regex field("\"([a-z0-9_]+)\": ");
    const std::set<std::string> fields(std::sregex_token_iterator(documents.begin(), documents.end(), field, 1),
                                       std::sregex_token_iterator());
    CHECK(fields.contains("folder_base64"));
    CHECK(fields.contains("path_base64"));
    const std::string text = textOfTheGuides();
    for (const auto& name : fields) {
        CAPTURE(name);
        CHECK(text.find('`' + name + '`') != std::string::npos);
    }
}
#endif

TEST_CASE("the guides name every command and option, and none that does not exist") {
    std::string help = runCli({"--help"}).output;
    const std::string text = textOfTheGuides();
    for (const auto& name : commands()) {
        CHECK(text == doctest::Contains(('`' + name).c_str()));
        help += runCli({name, "--help"}).output;
    }

    const std::set<std::string> documented = optionsIn(text);
    for (const auto& option : optionsIn(help)) {
        CAPTURE(option);
        CHECK(documented.contains(option));
    }
    const std::set<std::string> existing = optionsIn(help);
    for (const auto& option : optionsIn(readFile(guides() / "linea-de-comandos.md"))) {
        CAPTURE(option);
        CHECK(existing.contains(option));
    }
}
