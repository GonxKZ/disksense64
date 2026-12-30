#include <doctest/doctest.h>

#include "platform/util/trash_linux.h"
#include "tests/support/test_support.h"

#include <algorithm>
#include <atomic>
#include <csignal>
#include <map>
#include <set>
#include <thread>
#include <vector>

#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;
using platform::list_trash;
using platform::move_to_trash;
using platform::restore_from_trash;
using platform::TrashEntry;
using test_support::readFile;
using test_support::setVariable;
using test_support::TemporaryFolder;
using test_support::unsetVariable;
using test_support::writeFile;

namespace {

// Each test has a home and a trash of its own
class Home {
public:
    Home() {
        setVariable("HOME", path().string());
        setVariable("XDG_DATA_HOME", (path() / "data").string());
    }

    const fs::path& path() const { return m_folder.path(); }
    fs::path trash() const { return path() / "data/Trash"; }
    // The rest of the list belongs to whoever runs the tests: it has what there is in the trash of the other disks
    std::vector<TrashEntry> entries() const {
        std::vector<TrashEntry> entries = list_trash();
        std::erase_if(entries,
                      [&](const TrashEntry& entry) { return !entry.trashed_path.starts_with(path().string()); });
        return entries;
    }

private:
    TemporaryFolder m_folder;
};

std::vector<TrashEntry> entriesFrom(const fs::path& origin) {
    std::vector<TrashEntry> entries = list_trash();
    std::erase_if(entries, [&](const TrashEntry& entry) { return entry.original_path != origin.string(); });
    return entries;
}

TrashEntry entryFrom(const fs::path& origin) {
    const std::vector<TrashEntry> entries = entriesFrom(origin);
    REQUIRE(entries.size() == 1);
    return entries.front();
}

std::size_t countEntries(const fs::path& folder) {
    return static_cast<std::size_t>(std::distance(fs::directory_iterator(folder), fs::directory_iterator()));
}

unsigned permissions(const fs::path& path) { return static_cast<unsigned>(fs::status(path).permissions()); }

} // namespace

TEST_CASE("restoring does not replace the file that is now in that place") {
    const Home home;
    const fs::path file = home.path() / "documents/thesis.txt";
    writeFile(file, "old draft");
    REQUIRE(move_to_trash(file.string()));
    writeFile(file, "six months of work");
    const TrashEntry entry = entryFrom(file);

    CHECK_FALSE(restore_from_trash(entry));

    CHECK(readFile(file) == "six months of work");
    CHECK(readFile(entry.trashed_path) == "old draft");

    // It is still in the trash, so it can come back when the place is free
    fs::rename(file, home.path() / "documents/final.txt");
    CHECK(restore_from_trash(entry));
    CHECK(readFile(file) == "old draft");
    CHECK(home.entries().empty());
}

TEST_CASE("a link in that place is not replaced either, even if it points nowhere") {
    const Home home;
    const fs::path file = home.path() / "config";
    writeFile(file, "old");
    REQUIRE(move_to_trash(file.string()));
    fs::create_symlink("/does/not/exist", file);
    const TrashEntry entry = entryFrom(file);

    CHECK_FALSE(restore_from_trash(entry));

    CHECK(fs::read_symlink(file) == fs::path("/does/not/exist"));
    CHECK(readFile(entry.trashed_path) == "old");
}

TEST_CASE("a name with a line break cannot lead the file to another path") {
    const Home home;
    const fs::path settings = home.path() / ".bashrc";
    writeFile(settings, "mine");
    const fs::path file = home.path().string() + "/downloads/package\nPath=" + home.path().string() + "/.bashrc";
    writeFile(file, "hostile");

    REQUIRE(move_to_trash(file.string()));
    const TrashEntry entry = entryFrom(file);
    REQUIRE(restore_from_trash(entry));

    CHECK(readFile(file) == "hostile");
    CHECK(readFile(settings) == "mine");
}

TEST_CASE("it reads the notes of other programs and writes them in the same way") {
    const Home home;
    writeFile(home.trash() / "files/Canción de cuna.txt", "la la");
    writeFile(home.trash() / "info/Canción de cuna.txt.trashinfo",
              "[Trash Info]\nPath=" + home.path().string() +
                  "/M%C3%BAsica/Canci%C3%B3n%20de%20cuna.txt\nDeletionDate=2026-01-02T03:04:05\n");
    const TrashEntry song = entryFrom(home.path() / "Música/Canción de cuna.txt");
    CHECK(song.deletion_date == "2026-01-02T03:04:05");
    REQUIRE(restore_from_trash(song));
    CHECK(readFile(home.path() / "Música/Canción de cuna.txt") == "la la");

    const fs::path file = home.path() / "100%25 real ñ.txt";
    writeFile(file, "x");
    std::string trashed;
    REQUIRE(move_to_trash(file.string(), &trashed));
    const std::string note = readFile(home.trash() / "info" / (fs::path(trashed).filename().string() + ".trashinfo"));
    CHECK(note.starts_with("[Trash Info]\nPath="));
    CHECK(note == doctest::Contains("/100%2525%20real%20%C3%B1.txt\nDeletionDate=20"));
    const TrashEntry entry = entryFrom(file);
    CHECK(restore_from_trash(entry));
    CHECK(readFile(file) == "x");
}

TEST_CASE("a path relative to the data folder, as other programs may write it, is understood") {
    const Home home;
    writeFile(home.trash() / "files/a.txt", "a");
    writeFile(home.trash() / "info/a.txt.trashinfo",
              "[Trash Info]\nPath=folder/a.txt\nDeletionDate=2026-01-02T03:04:05\n");
    CHECK(entriesFrom(home.path() / "data/folder/a.txt").size() == 1);
}

TEST_CASE("a note that is not to be trusted does not say where to restore") {
    const Home home;
    const fs::path outside = home.path() / "elsewhere/x";
    const auto add = [&](const std::string& name, const std::string& note) {
        writeFile(home.trash() / "files" / name, name);
        writeFile(home.trash() / "info" / (name + ".trashinfo"), note);
    };
    add("no-header", "Path=" + outside.string() + "\nDeletionDate=2026-01-02T03:04:05\n");
    add("goes-up", "[Trash Info]\nPath=../../elsewhere/x\nDeletionDate=2026-01-02T03:04:05\n");
    add("goes-up-inside",
        "[Trash Info]\nPath=" + home.path().string() + "/a/../../x\nDeletionDate=2026-01-02T03:04:05\n");
    add("zero", "[Trash Info]\nPath=" + outside.string() + "%00.txt\nDeletionDate=2026-01-02T03:04:05\n");
    add("nothing", "[Trash Info]\n");
    add("huge", "[Trash Info]\n" + std::string(std::size_t{4} << 20, '#') + "\nPath=" + outside.string() + "\n");
    writeFile(home.trash() / "files/link", "link");
    writeFile(home.path() / "note", "[Trash Info]\nPath=" + outside.string() + "\nDeletionDate=2026-01-02T03:04:05\n");
    fs::create_symlink(home.path() / "note", home.trash() / "info/link.trashinfo");
    writeFile(home.trash() / "files/pipe", "pipe");
    REQUIRE(mkfifo((home.trash() / "info/pipe.trashinfo").c_str(), 0600) == 0);
    writeFile(home.trash() / "files/without-note", "without-note");

    // They are still in the trash, so the list says it, but without an origin nothing can be restored by mistake
    const auto entries = home.entries();
    CHECK(entries.size() == 9);
    for (const TrashEntry& entry : entries) {
        CAPTURE(entry.trashed_path);
        CHECK(entry.original_path.empty());
        CHECK_FALSE(restore_from_trash(entry));
        CHECK(fs::exists(entry.trashed_path));
    }
    CHECK_FALSE(fs::exists(outside));
}

TEST_CASE("of two paths in a note, the first one counts") {
    const Home home;
    writeFile(home.trash() / "files/a", "a");
    writeFile(home.trash() / "info/a.trashinfo", "[Trash Info]\nPath=" + home.path().string() +
                                                     "/first\nPath=" + home.path().string() +
                                                     "/second\nDeletionDate=2026-01-02T03:04:05\n");
    CHECK(entriesFrom(home.path() / "first").size() == 1);
}

TEST_CASE("a date with other things in it is not shown") {
    const Home home;
    writeFile(home.trash() / "files/a", "a");
    writeFile(home.trash() / "info/a.trashinfo",
              "[Trash Info]\nPath=" + home.path().string() + "/a\nDeletionDate=\x1b[2J2026-01-02T03:04:05\n");
    const TrashEntry entry = entryFrom(home.path() / "a");
    CHECK(entry.deletion_date.empty());
}

TEST_CASE("a link goes to the trash, not what it points to") {
    const Home home;
    const fs::path broken = home.path() / "broken";
    fs::create_symlink("/does/not/exist", broken);
    REQUIRE(move_to_trash(broken.string()));
    const TrashEntry entry = entryFrom(broken);
    REQUIRE(restore_from_trash(entry));
    CHECK(fs::read_symlink(broken) == fs::path("/does/not/exist"));

    const fs::path file = home.path() / "file.txt";
    writeFile(file, "content");
    fs::create_symlink(file, home.path() / "link");
    REQUIRE(move_to_trash((home.path() / "link").string()));
    CHECK(readFile(file) == "content");
}

TEST_CASE("what is already in the trash is not replaced, also when it has no note") {
    const Home home;
    fs::create_directories(home.trash() / "files");
    fs::create_symlink("/some/target", home.trash() / "files/config");
    const fs::path file = home.path() / "other/config";
    writeFile(file, "new");
    std::string trashed;
    REQUIRE(move_to_trash(file.string(), &trashed));
    CHECK(fs::read_symlink(home.trash() / "files/config") == fs::path("/some/target"));
    CHECK(readFile(trashed) == "new");
}

TEST_CASE("if the note cannot be written, the file stays where it was") {
    const Home home;
    const fs::path file = home.path() / "contract.pdf";
    writeFile(file, "signature");

    SUBCASE("because there is something else where the notes go") {
        writeFile(home.trash() / "info", "this is not a folder");
        CHECK_FALSE(move_to_trash(file.string()));
        CHECK(countEntries(home.trash() / "files") == 0);
    }
    SUBCASE("because the disk is full") {
        // In another process, because the limit is for all that the process writes
        const pid_t child = fork();
        REQUIRE(child >= 0);
        if (child == 0) {
            const rlimit nothing{0, 0};
            std::signal(SIGXFSZ, SIG_IGN);
            const bool limited = setrlimit(RLIMIT_FSIZE, &nothing) == 0;
            _exit(limited && !move_to_trash(file.string()) ? 0 : 1);
        }
        int status = 0;
        REQUIRE(waitpid(child, &status, 0) == child);
        CHECK(status == 0);
        CHECK(countEntries(home.trash() / "files") == 0);
        CHECK(countEntries(home.trash() / "info") == 0);
    }
    CHECK(readFile(file) == "signature");
}

TEST_CASE("a relative path comes back to its folder, not to the one where the program is then") {
    const Home home;
    const fs::path before = fs::current_path();
    writeFile(home.path() / "project/notes.md", "notes");
    fs::create_directories(home.path() / "other");

    fs::current_path(home.path() / "project");
    const bool moved = move_to_trash("notes.md");
    fs::current_path(home.path() / "other");
    const std::vector<TrashEntry> entries = entriesFrom(home.path() / "project/notes.md");
    const bool restored = entries.size() == 1 && restore_from_trash(entries.front());
    fs::current_path(before);

    CHECK(moved);
    CHECK(restored);
    CHECK(readFile(home.path() / "project/notes.md") == "notes");
    CHECK(countEntries(home.path() / "other") == 0);
}

TEST_CASE("many threads can send files with the same name at the same time and none is lost") {
    const Home home;
    constexpr int kThreads = 8;
    constexpr int kFiles = 400;
    const auto file = [&](int thread, int number) {
        return home.path() / std::to_string(thread) / std::to_string(number) / "same.dat";
    };
    const auto content = [](int thread, int number) { return std::to_string(thread) + "/" + std::to_string(number); };
    for (int thread = 0; thread < kThreads; ++thread) {
        for (int number = 0; number < kFiles; ++number)
            writeFile(file(thread, number), content(thread, number));
    }

    std::atomic<int> moved = 0;
    std::vector<std::thread> threads;
    for (int thread = 0; thread < kThreads; ++thread) {
        threads.emplace_back([&, thread] {
            for (int number = 0; number < kFiles; ++number)
                moved += move_to_trash(file(thread, number).string()) ? 1 : 0;
        });
    }
    // Looking at the trash while it changes must not break anything either
    for (int i = 0; i < 5; ++i)
        list_trash();
    for (std::thread& thread : threads)
        thread.join();

    CHECK(moved == kThreads * kFiles);
    CHECK(countEntries(home.trash() / "files") == kThreads * kFiles);
    CHECK(countEntries(home.trash() / "info") == kThreads * kFiles);

    int restored = 0;
    for (const TrashEntry& entry : home.entries())
        restored += restore_from_trash(entry) ? 1 : 0;
    CHECK(restored == kThreads * kFiles);
    int same = 0;
    for (int thread = 0; thread < kThreads; ++thread) {
        for (int number = 0; number < kFiles; ++number)
            same += readFile(file(thread, number)) == content(thread, number) ? 1 : 0;
    }
    CHECK(same == kThreads * kFiles);
    CHECK(countEntries(home.trash() / "files") == 0);
    CHECK(countEntries(home.trash() / "info") == 0);
}

TEST_CASE("the trash is where XDG_DATA_HOME says, or in the home if it is not an absolute path") {
    const Home home;
    const auto send = [&] {
        writeFile(home.path() / "file.txt", "x");
        std::string trashed;
        REQUIRE(move_to_trash((home.path() / "file.txt").string(), &trashed));
        return fs::path(trashed);
    };

    CHECK(send() == home.path() / "data/Trash/files/file.txt");
    setVariable("XDG_DATA_HOME", "relative/folder");
    CHECK(send() == home.path() / ".local/share/Trash/files/file.txt");
    unsetVariable("XDG_DATA_HOME");
    CHECK(send().parent_path() == home.path() / ".local/share/Trash/files");
}

TEST_CASE("without a home nothing goes to the trash, and what was there can still come back") {
    const Home home;
    const fs::path file = home.path() / "file.txt";
    writeFile(file, "x");
    std::string trashed;
    REQUIRE(move_to_trash(file.string(), &trashed));
    const TrashEntry entry{trashed, file.string(), ""};

    unsetVariable("HOME");
    unsetVariable("XDG_DATA_HOME");
    CHECK(restore_from_trash(entry));
    CHECK(readFile(file) == "x");
    CHECK_FALSE(fs::exists(home.trash() / "info/file.txt.trashinfo"));

    CHECK_FALSE(move_to_trash(file.string()));
    CHECK(readFile(file) == "x");

    setVariable("HOME", "");
    CHECK_FALSE(move_to_trash(file.string()));
    CHECK(readFile(file) == "x");
}

TEST_CASE("only the person can look inside the trash") {
    const Home home;
    const mode_t before = umask(022);
    writeFile(home.path() / "private/salaries.txt", "x");
    std::string trashed;
    const bool moved = move_to_trash((home.path() / "private/salaries.txt").string(), &trashed);
    umask(before);

    REQUIRE(moved);
    CHECK(permissions(home.trash()) == 0700);
    CHECK(permissions(home.trash() / "files") == 0700);
    CHECK(permissions(home.trash() / "info") == 0700);
    CHECK(permissions(home.trash() / "info/salaries.txt.trashinfo") == 0600);
}

TEST_CASE("a file with the longest name that the disk admits also fits in the trash") {
    const Home home;
    std::string name;
    while (name.size() < 250)
        name += "ñ";
    name += ".text";
    REQUIRE(name.size() == 255);
    for (const char* content : {"first", "second"}) {
        writeFile(home.path() / name, content);
        REQUIRE(move_to_trash((home.path() / name).string()));
    }
    const std::vector<TrashEntry> entries = home.entries();
    REQUIRE(entries.size() == 2);
    const std::string content = readFile(entries[0].trashed_path);
    CHECK(restore_from_trash(entries[0]));
    CHECK(readFile(home.path() / name) == content);
}

TEST_CASE("a folder goes with everything inside") {
    const Home home;
    const fs::path folder = home.path() / "photos";
    writeFile(folder / "2025/one.jpg", "one");
    writeFile(folder / "2026/two.jpg", "two");
    const auto before = test_support::readTree(folder);
    REQUIRE(move_to_trash(folder.string() + "/"));
    CHECK_FALSE(fs::exists(folder));
    const TrashEntry entry = entryFrom(folder);
    REQUIRE(restore_from_trash(entry));
    CHECK(test_support::readTree(folder) == before);
}

TEST_CASE("what is in the trash cannot be sent to the trash, because it would forget where it comes from") {
    const Home home;
    const fs::path file = home.path() / "file.txt";
    writeFile(file, "x");
    std::string trashed;
    REQUIRE(move_to_trash(file.string(), &trashed));
    CHECK_FALSE(move_to_trash(trashed));
    CHECK_FALSE(move_to_trash(home.trash().string()));
    CHECK(entriesFrom(file).size() == 1);
}

TEST_CASE("in another disk it uses the trash that the administrator has prepared, if it is well done") {
    const TemporaryFolder disk;
    const uid_t person = getuid();
    const std::string id = std::to_string(person);
    const auto folders = [&](bool create) {
        std::vector<std::string> names;
        for (const auto& folder : platform::trash_folders_at(disk.path(), person, create)) {
            CHECK(folder.base == disk.path());
            CHECK_FALSE(folder.home);
            names.push_back(folder.path.lexically_relative(disk.path()).string());
        }
        return names;
    };
    const auto own = std::vector<std::string>{".Trash-" + id};

    SUBCASE("without one, each person has theirs, and only trashing creates it") {
        CHECK(folders(false).empty());
        CHECK(folders(true) == own);
        CHECK(permissions(disk.path() / own[0]) == 0700);
        CHECK(folders(false) == own);
    }
    SUBCASE("the shared one goes first") {
        fs::create_directory(disk.path() / ".Trash");
        REQUIRE(chmod((disk.path() / ".Trash").c_str(), 01777) == 0);
        CHECK(folders(true) == std::vector<std::string>{".Trash/" + id, own[0]});
        CHECK(permissions(disk.path() / ".Trash" / id) == 0700);
    }
    SUBCASE("without the sticky bit anybody could take the files") {
        fs::create_directory(disk.path() / ".Trash");
        REQUIRE(chmod((disk.path() / ".Trash").c_str(), 0777) == 0);
        CHECK(folders(true) == own);
    }
    SUBCASE("a link could lead anywhere") {
        fs::create_directory(disk.path() / "elsewhere");
        REQUIRE(chmod((disk.path() / "elsewhere").c_str(), 01777) == 0);
        fs::create_directory_symlink("elsewhere", disk.path() / ".Trash");
        CHECK(folders(true) == own);
        CHECK(countEntries(disk.path() / "elsewhere") == 0);
    }
    SUBCASE("neither is the own one used if it is a link") {
        fs::create_directory(disk.path() / "elsewhere");
        fs::create_directory_symlink("elsewhere", disk.path() / own[0]);
        CHECK(folders(true).empty());
    }
}

TEST_CASE("a trash that belongs to somebody else is not used, even with the right name") {
    const TemporaryFolder disk;
    const uid_t other = getuid() + 1;
    fs::create_directory(disk.path() / (".Trash-" + std::to_string(other)));
    CHECK(platform::trash_folders_at(disk.path(), other, true).empty());
}

TEST_CASE("a disk that comes from somebody else cannot restore outside itself") {
    const Home home;
    const fs::path disk = home.path() / "usb";
    const platform::TrashFolder trash{disk / ".Trash-1000", disk, false};
    fs::create_directories(home.path() / ".config/autostart");
    fs::create_directories(disk / "photos");
    fs::create_directory_symlink(home.path() / ".config/autostart", disk / "summer");
    const auto originOf = [&](const std::string& path) {
        writeFile(trash.path / "files/a", "a");
        writeFile(trash.path / "info/a.trashinfo",
                  "[Trash Info]\nPath=" + path + "\nDeletionDate=2026-01-02T03:04:05\n");
        const auto entries = platform::entries_of(trash);
        REQUIRE(entries.size() == 1);
        return entries[0].original_path;
    };
    CHECK(originOf("photos/a") == (disk / "photos/a").string());
    CHECK(originOf("gone/a") == (disk / "gone/a").string());
    CHECK(originOf((disk / "photos/a").string()) == (disk / "photos/a").string());
    CHECK(originOf((home.path() / ".config/autostart/a.desktop").string()).empty());
    CHECK(originOf("../.config/autostart/a.desktop").empty());
    CHECK(originOf("summer/a.desktop").empty());
    CHECK(originOf("summer/new/a.desktop").empty());
}

TEST_CASE("if a file cannot come back, the folder that was created for it goes away") {
    const Home home;
    const fs::path file = home.path() / "a.txt";
    writeFile(file, "x");
    REQUIRE(move_to_trash(file.string()));
    TrashEntry entry = entryFrom(file);
    // It is in another disk, and this function does not copy
    const fs::path folder = "/dev/shm/disksense64-test-" + std::to_string(getpid());
    entry.original_path = (folder / "inside/a.txt").string();

    CHECK_FALSE(restore_from_trash(entry));

    CHECK_FALSE(fs::exists(folder));
    CHECK(readFile(entry.trashed_path) == "x");
}

TEST_CASE("a file of another disk goes to the trash of that disk") {
    const Home home;
    char pattern[] = "/dev/shm/disksense64-test-XXXXXX";
    REQUIRE(mkdtemp(pattern) != nullptr);
    const fs::path folder = pattern;
    const fs::path file = folder / "usb.txt";
    const fs::path trash = "/dev/shm/.Trash-" + std::to_string(getuid());
    writeFile(file, "x");

    std::string trashed;
    const bool moved = move_to_trash(file.string(), &trashed);
    CHECK(moved);
    CHECK_FALSE(fs::exists(file));
    if (moved) {
        CHECK(fs::path(trashed).parent_path() == trash / "files");
        CHECK(permissions(trash) == 0700);
        CHECK_FALSE(fs::exists(home.trash() / "files/usb.txt"));
        // Its path is relative, because the disk can be somewhere else the next time
        const std::string name = fs::path(trashed).filename().string();
        const std::string note = readFile(trash / "info" / (name + ".trashinfo"));
        CHECK(note == doctest::Contains("Path=" + folder.filename().string() + "/usb.txt\n"));

        const std::vector<TrashEntry> entries = entriesFrom(file);
        CHECK(entries.size() == 1);
        for (const TrashEntry& entry : entries)
            CHECK(restore_from_trash(entry));
        CHECK(readFile(file) == "x");
    }

    fs::remove_all(folder);
    for (const char* each : {"files", "info", ""}) {
        std::error_code notEmpty;
        fs::remove(trash / each, notEmpty);
    }
}
