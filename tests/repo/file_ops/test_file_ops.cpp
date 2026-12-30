// Only core/actions changes the files of a person: docs/decisiones/0002-una-sola-puerta.md says why. This looks in the
// code of the two programs for the calls that move, delete, link or cut files, and fails if there is one that is
// neither there nor in the folders that only touch the files of the program itself.
//
// The lists of this folder name the calls that are still outside. They only get shorter.

#include <doctest/doctest.h>

#include "tests/repo/file_ops/file_calls.h"
#include "tests/support/test_support.h"

#include <algorithm>
#include <regex>
#include <set>

namespace fs = std::filesystem;
using file_calls::Call;

namespace {

std::vector<std::string> namesIn(const std::string& source) {
    std::vector<std::string> names;
    for (const Call& call : file_calls::find(source))
        names.push_back(call.name);
    return names;
}

bool canChangeFiles(const std::string& path) {
    static const std::regex folders("(\\.\\.|build|tests|benchmarks|platform|core/(actions|index|report))/.*");
    return std::regex_match(path, folders);
}

// The files that the two programs are made of, and the headers next to them
std::set<std::string> filesOfThePrograms() {
    const std::string commands = test_support::readFile(COMPILE_COMMANDS);
    const std::regex entry("\"file\": \"([^\"]+)\"");
    std::set<std::string> files;
    for (std::sregex_iterator match(commands.begin(), commands.end(), entry), end; match != end; ++match) {
        const fs::path source = (*match)[1].str();
        const std::string path = source.lexically_relative(REPOSITORY).string();
        if (canChangeFiles(path))
            continue;
        files.insert(path);
        for (const auto& near : fs::directory_iterator(source.parent_path())) {
            if (near.path().extension() == ".h" || near.path().extension() == ".hpp")
                files.insert(near.path().lexically_relative(REPOSITORY).string());
        }
    }
    return files;
}

} // namespace

TEST_CASE("it finds the calls that change files, whoever they belong to") {
    CHECK(namesIn("if (unlink(path) != 0) return;") == std::vector<std::string>{"unlink"});
    CHECK(namesIn("return ::rename(a, b);") == std::vector<std::string>{"rename"});
    CHECK(namesIn("std::filesystem::remove_all(folder);") == std::vector<std::string>{"remove_all"});
    CHECK(namesIn("fs::rename(a, b, error); fs::resize_file(a, 0);") ==
          std::vector<std::string>{"rename", "resize_file"});
    CHECK(namesIn("BOOL ok = DeleteFileW(path);") == std::vector<std::string>{"DeleteFileW"});
    CHECK(namesIn("QFile::remove(path); QFile(path).rename(other); QDir(path).removeRecursively();") ==
          std::vector<std::string>{"remove", "rename", "removeRecursively"});
    CHECK(namesIn("QFile file(path);\nfile.remove();") == std::vector<std::string>{"remove"});
    CHECK(namesIn("platform::discard(place); platform::move_to_trash(path);") ==
          std::vector<std::string>{"discard", "move_to_trash"});
}

TEST_CASE("it does not mistake for them what only has the same name") {
    for (const char* source : {
             "// unlink(path)",
             "/* rename(a,\n b) */",
             "log(\"remove(x)\"); log(R\"(unlink(x) \" )\"); char c = '\"'; // unlink(x)",
             "m_scheduled.remove(id); tasks->remove(id);",
             "bool remove(int id); void Tasks::rename(int id) {}",
             "std::exchange(a, b); int n = 1'000'000; list.link(a);",
             "int unlink = 0; remove_name;",
         }) {
        CAPTURE(source);
        CHECK(namesIn(source).empty());
    }
}

TEST_CASE("it says the file and the line, and the lists do not hide a new call") {
    const std::string source = "#include <unistd.h>\n\nvoid clean(const char* path) {\n    unlink(path);\n}\n";
    const auto lists = file_calls::readList("cleanup.txt", "core/clean*/old.cpp unlink 1\n");

    const auto found = file_calls::problems(
        {{"core/scan/scanner.cpp", file_calls::find(source)}, {"core/cleanup/old.cpp", file_calls::find(source)}},
        lists);
    REQUIRE(found.size() == 1);
    CHECK(found[0] == "core/scan/scanner.cpp:4: unlink() changes files outside core/actions");

    CHECK(file_calls::problems({{"core/cleanup/old.cpp", file_calls::find(source + source)}}, lists) ==
          std::vector<std::string>{"core/cleanup/old.cpp:9: unlink() changes files outside core/actions"});
    CHECK(file_calls::problems({}, lists).size() == 1);
}

TEST_CASE("only core/actions changes the files of a person") {
    const std::set<std::string> paths = filesOfThePrograms();
    // Both programs have to be there
    REQUIRE(paths.contains("apps/DiskSense.Cli/main.cpp"));
    REQUIRE(paths.contains("apps/DiskSense.Gui/main.cpp"));
    REQUIRE(paths.size() > 50);

    std::map<std::string, std::vector<Call>> calls;
    for (const std::string& path : paths)
        calls[path] = file_calls::find(test_support::readFile(fs::path(REPOSITORY) / path));

    std::vector<file_calls::Allowed> lists;
    for (const auto& file : fs::directory_iterator(fs::path(REPOSITORY) / "tests/repo/file_ops")) {
        if (file.path().extension() != ".txt" || file.path().filename() == "CMakeLists.txt")
            continue;
        for (auto& line : file_calls::readList(file.path().filename().string(), test_support::readFile(file.path())))
            lists.push_back(std::move(line));
    }

    for (const std::string& problem : file_calls::problems(calls, lists))
        FAIL_CHECK(problem);
}
