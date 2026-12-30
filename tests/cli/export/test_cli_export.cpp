#include <doctest/doctest.h>

#include <fstream>
#include <sstream>

#include "apps/DiskSense.Cli/program.h"
#include "tests/cli/support/cli.h"

namespace fs = std::filesystem;
using test_support::check;
using test_support::CliResult;
using test_support::Playground;

// The index has the files of each test, whatever a scan of the program saves. They are in the order of their paths,
// which is the one that the index gives.
struct File {
    std::string path;
    uint64_t size;
};

static cli::ExitCode runWith(const std::vector<File>& files, const std::vector<std::string>& arguments,
                             std::ostream& out, std::ostream& err) {
    // No scan gives a path such as "/a/." or "/a//", so an index can write it in another way
    for (const auto& file : files)
        REQUIRE(fs::path(file.path).lexically_normal().generic_string() == file.path);

    const test_support::TemporaryFolder folder;
    const auto openIndex = [&] {
        auto index = std::make_unique<LSMIndex>(folder.path().string());
        for (size_t i = 0; i < files.size(); ++i) {
            FileEntry entry(1, i + 1, i + 1, files[i].size);
            entry.fullPath = files[i].path;
            index->put(entry);
        }
        return index;
    };
    return cli::run(arguments, {out, err, false, openIndex});
}

static CliResult runWith(const std::vector<File>& files, const std::vector<std::string>& arguments) {
    std::ostringstream out;
    std::ostringstream err;
    const cli::ExitCode code = runWith(files, arguments, out, err);
    return {static_cast<int>(code), out.str(), err.str()};
}

static std::vector<File> twoFiles() { return {{"/a/notes.txt", 5}, {"/a/photo.jpg", 70000}}; }

TEST_CASE("without a saved scan it fails, says why and does not create the file") {
    const Playground folder;
    for (const char* format : {"json", "csv"}) {
        CAPTURE(format);
        for (const char* file : {"files.out", "-"}) {
            const auto result = runWith({}, {"export", format, file});
            CHECK(result.exitCode == 1);
            CHECK(result.output == "");
            CHECK(result.errors == "Nothing to export: there is no saved scan. See docs/guia/indice.md\n");
        }
        // Nobody has scanned anything in the home of this test
        check({{{"export", format, "files.out"}, 1, "", "no saved scan"}});
    }
}

TEST_CASE("it writes the list and says how many files it has") {
    const Playground folder;

    const auto json = runWith(twoFiles(), {"export", "json", "files.json"});
    CHECK(json.exitCode == 0);
    CHECK(json.output == "Exported 2 entries to files.json\n");
    CHECK(json.errors == "");
    CHECK(test_support::readFile("files.json") == R"([
  {"path": "/a/notes.txt", "size": 5},
  {"path": "/a/photo.jpg", "size": 70000}
]
)");

    const auto csv = runWith(twoFiles(), {"export", "csv", "files.csv", "--quiet"});
    CHECK(csv.exitCode == 0);
    CHECK(csv.output == "");
    CHECK(csv.errors == "");
    CHECK(test_support::readFile("files.csv") ==
          "path,size,path_base64\n\"/a/notes.txt\",5,\n\"/a/photo.jpg\",70000,\n");
}

TEST_CASE("--json says in a document what it has written") {
    const Playground folder;
    const auto result = runWith(twoFiles(), {"export", "csv", "files.csv", "--json"});
    CHECK(result.exitCode == 0);
    CHECK(result.output == "{\n  \"path\": \"files.csv\",\n  \"format\": \"csv\",\n  \"files\": 2\n}\n");
    CHECK(result.errors == "Exported 2 entries to files.csv\n");
}

TEST_CASE("with a dash the list goes to the standard output, and the messages to the other one") {
    const Playground folder;
    const auto result = runWith(twoFiles(), {"export", "csv", "-"});
    CHECK(result.exitCode == 0);
    CHECK(result.output == "path,size,path_base64\n\"/a/notes.txt\",5,\n\"/a/photo.jpg\",70000,\n");
    CHECK(result.errors == "Exported 2 entries to the standard output\n");
    CHECK_FALSE(fs::exists("-"));

    CHECK(runWith(twoFiles(), {"export", "csv", "./-"}).exitCode == 0);
    CHECK(test_support::readFile("-") == result.output);
}

TEST_CASE("a list that could not be written is an error, and does not say that it has exported") {
    const Playground folder;
    const auto before = test_support::readTree(fs::current_path());
    std::vector<std::string> impossible = {"not/there/files.json", "a", "a/one.bin/files.json"};
#ifndef _WIN32
    impossible.push_back("/dev/full");
#endif
    for (const auto& file : impossible) {
        for (const char* format : {"json", "csv"}) {
            CAPTURE(file);
            const auto result = runWith(twoFiles(), {"export", format, file});
            CHECK(result.exitCode == 1);
            CHECK(result.output == "");
            CHECK(result.errors == doctest::Contains(("The file " + file + " could not be written").c_str()));
            CHECK(result.errors != doctest::Contains("Exported"));
        }
    }
    CHECK(test_support::readTree(fs::current_path()) == before);
}

#ifndef _WIN32
TEST_CASE("neither does a list that fills up the disk through the standard output") {
    std::ofstream full("/dev/full");
    std::ostringstream err;
    CHECK(runWith(twoFiles(), {"export", "csv", "-"}, full, err) == cli::ExitCode::Failed);
    CHECK(err.str() == "The standard output could not be written\n");
}
#endif

TEST_CASE("wrong arguments are an error that names them") {
    const Playground folder;
    check({
        {{"export"}, 2, "", "is required"},
        {{"export", "json"}, 2, "", "file is required"},
        {{"export", "xml", "files.xml"}, 2, "", "format: xml"},
        {{"export", "json", "-", "--json"}, 2, "", "--json and \"-\" cannot go together"},
        {{"export", "json", "files.json", "more.json"}, 2, "", "not expected: more.json"},
    });
}

#if defined(PYTHON) && !defined(_WIN32) // which does not have these names
TEST_CASE("Python reads the same files that there are, whatever their names") {
    const Playground folder;
    const std::vector<std::string> pieces = {
        "a",        "\"",           "\\",      ",",           "\n",   "\r",   "\t",   "\b",
        "\033",     "\x7F",         "'",       ";",           " ",    "=",    "ñ",    "😀",
        "\u0085",   "\u009B",       "\u2028",  "\xC3",        "\xE9", "\x9B", "\xFF", "\xE2\x82",
        "\xC0\xAF", "\xED\xA0\x80", "\\u0041", "path_base64", "\"\"", "\r\n", "null"};
    std::map<std::string, uint64_t> sizes; // in the order of the bytes, like the index
    for (const auto& one : pieces) {
        for (const auto& other : pieces)
            sizes["/names/" + one + other] = sizes.size();
    }
    for (int byte = 1; byte < 256; ++byte) {
        if (byte != '.' && byte != '/') // no file can have these names
            sizes["/bytes/" + std::string(1, static_cast<char>(byte))] =
                UINT64_C(1) << 53 | static_cast<uint64_t>(byte);
    }
    std::vector<File> files;
    std::string truth;
    for (const auto& [path, size] : sizes) {
        files.push_back({path, size});
        static const char digits[] = "0123456789abcdef";
        for (const char c : path) {
            truth += digits[static_cast<unsigned char>(c) >> 4];
            truth += digits[static_cast<unsigned char>(c) & 15];
        }
        truth += ' ' + std::to_string(size) + '\n';
    }
    test_support::writeFile("./truth", truth);

    REQUIRE(runWith(files, {"export", "json", "files.json"}).exitCode == 0);
    REQUIRE(runWith(files, {"export", "csv", "files.csv"}).exitCode == 0);

    const auto result = test_support::runShell("'" PYTHON "' -I '" READER "'");
    CHECK(result.errors == "");
    CHECK(result.output == std::to_string(files.size()) + " files\n");
    CHECK(test_support::runShell("'" PYTHON "' -I -m json.tool files.json").exitCode == 0);
}
#endif
