// The trash is shared with the file manager, so each one has to understand what the other leaves there. gio is the
// command of GNOME for it.

#include <doctest/doctest.h>

#include "platform/util/trash.h"
#include "tests/support/test_support.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>

namespace fs = std::filesystem;
using platform::TrashEntry;
using test_support::readFile;
using test_support::setVariable;
using test_support::TemporaryFolder;
using test_support::writeFile;

namespace {

// Its services start and end with the command, and use a folder of their own instead of the one of the desktop
std::string gio(const std::string& arguments) {
    const std::string command = "dbus-run-session -- gio " + arguments;
    // NOLINTNEXTLINE(cert-env33-c): the shell is what a person uses, and the command is written here
    FILE* const pipe = popen(command.c_str(), "r");
    REQUIRE(pipe != nullptr);
    std::string output;
    std::array<char, 4096> block{};
    while (fgets(block.data(), static_cast<int>(block.size()), pipe) != nullptr)
        output += block.data();
    const int status = pclose(pipe);
    INFO(output);
    REQUIRE(status == 0);
    return output;
}

struct Desktop {
    Desktop() {
        const fs::path runtime = folder.path() / "runtime";
        fs::create_directories(runtime);
        fs::permissions(runtime, fs::perms::owner_all);
        setVariable("HOME", folder.path().string());
        setVariable("XDG_DATA_HOME", (folder.path() / "data").string());
        setVariable("XDG_RUNTIME_DIR", runtime.string());
        setVariable("GVFS_DISABLE_FUSE", "1");
        setVariable("LC_ALL", "C.UTF-8");
    }

    TemporaryFolder folder;
};

} // namespace

TEST_CASE("the file manager shows and restores what the program has sent to the trash") {
    const Desktop desktop;
    const fs::path file = desktop.folder.path() / "files/Canción 100% \"real\".txt";
    writeFile(file, "la la");
    std::string trashed;
    REQUIRE(platform::move_to_trash(file.string(), &trashed));

    const std::string list = gio("trash --list");
    CHECK(list == doctest::Contains("\t" + file.string() + "\n"));

    const std::string address = list.substr(0, list.find('\t'));
    gio("trash --restore '" + address + "'");
    CHECK(readFile(file) == "la la");
    CHECK_FALSE(fs::exists(trashed));
}

TEST_CASE("the program shows and restores what the file manager has sent to the trash") {
    const Desktop desktop;
    const fs::path file = desktop.folder.path() / "files/Canción 100% \"real\".txt";
    writeFile(file, "la la");
    gio("trash '" + file.string() + "'");
    REQUIRE_FALSE(fs::exists(file));

    const std::vector<TrashEntry> entries = platform::list_trash();
    const auto entry = std::find_if(entries.begin(), entries.end(),
                                    [&](const TrashEntry& each) { return each.original_path == file.string(); });
    REQUIRE(entry != entries.end());
    CHECK(entry->deletion_date.size() == std::string("2026-12-30T08:00:00").size());
    CHECK(platform::restore_from_trash(*entry));
    CHECK(readFile(file) == "la la");
}
