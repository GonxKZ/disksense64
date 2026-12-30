#include "tests/unit/actions/linux_support.h"

#include <atomic>
#include <csignal>
#include <fstream>
#include <thread>

#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/xattr.h>

using namespace test_support;
using actions::FileState;
using actions::Item;
using actions::Outcome;
using actions::Reason;
using actions::Report;

namespace {

bool allDone(const Report& report) {
    return !report.error && count(report.results, Outcome::done) == report.results.size();
}

fs::path journalOf(const Home& home, const std::string& id) { return home.journals() / (id + ".txt"); }

} // namespace

TEST_CASE("between two disks the file is copied with its date, its permissions and its attributes") {
    const Home home;
    const OtherDisk disk;
    const fs::path file = disk.path() / "run.sh";
    writeFile(file, std::string(3'000'000, 'x'));
    fs::permissions(file, fs::perms::owner_all);
    const timespec times[] = {{0, UTIME_OMIT}, {1'000'000'000, 123'456'700}};
    REQUIRE(utimensat(AT_FDCWD, file.c_str(), times, 0) == 0);
    fs::create_symlink("run.sh", disk.path() / "link");
    fs::create_directories(disk.path() / "empty");
    const auto before = snapshot(disk.path());

    const Report report =
        actions::quarantine({itemAt(file), itemAt(disk.path() / "link"), itemAt(disk.path() / "empty")}, {}, forReal());

    REQUIRE(allDone(report));
    CHECK(report.results[0].copied);
    CHECK(report.results[0].freed >= 3'000'000);
    CHECK(snapshot(disk.path()).empty());
    CHECK(snapshot(report.results[0].destination.parent_path()) == before);

    CHECK(allDone(actions::undo(report.id, forReal())));
    CHECK(snapshot(disk.path()) == before);
}

TEST_CASE("only files, links and empty folders go to another disk, and a simulation says so") {
    const Home home;
    const OtherDisk disk;
    writeFile(disk.path() / "folder/a.txt", "a");
    REQUIRE(mkfifo((disk.path() / "pipe").c_str(), 0600) == 0);
    const std::vector<Item> items{itemAt(disk.path() / "folder"), itemAt(disk.path() / "pipe")};

    for (const Report& report : {actions::quarantine(items, {}), actions::quarantine(items, {}, forReal())}) {
        REQUIRE(count(report.results, Outcome::skipped) == 2);
        CHECK(report.results[0].reason == Reason::other_disk);
        CHECK(report.results[1].reason == Reason::not_a_file);
    }

    CHECK(readFile(disk.path() / "folder/a.txt") == "a");
    CHECK(fs::is_fifo(disk.path() / "pipe"));
    CHECK_FALSE(fs::exists(platform::data_folder() / "quarantine"));
}

TEST_CASE("a hard link does not join two disks") {
    const Home home;
    const OtherDisk disk;
    writeFile(disk.path() / "a", "same");
    writeFile(home.files() / "b", "same");
    const Report report = actions::hard_link({repeatedItem(disk.path() / "a", home.files() / "b")}, forReal());
    REQUIRE(report.results.size() == 1);
    CHECK(report.results[0].reason == Reason::other_disk);
}

TEST_CASE("a hard link gives the attributes back when it is undone") {
    const Home home;
    const fs::path file = home.files() / "a";
    const fs::path kept = home.files() / "b";
    writeFile(file, "same");
    writeFile(kept, "same");
    const std::string label("red\nand blue ;\0", 15);
    REQUIRE(setxattr(file.c_str(), "user.label", label.data(), label.size(), 0) == 0);

    const Report report = actions::hard_link({repeatedItem(file, kept)}, forReal());
    REQUIRE(allDone(report));
    CHECK(getxattr(file.c_str(), "user.label", nullptr, 0) < 0);
    REQUIRE(allDone(actions::undo(report.id, forReal())));

    std::string value(64, '?');
    const ssize_t size = getxattr(file.c_str(), "user.label", value.data(), value.size());
    REQUIRE(size == static_cast<ssize_t>(label.size()));
    value.resize(label.size());
    CHECK(value == label);
    CHECK(getxattr(kept.c_str(), "user.label", nullptr, 0) < 0);
}

TEST_CASE("the journal understands any name") {
    const Home home;
    const std::string names[] = {
        "with spaces and ; signs ;",
        "line\nplan file=0 way=erase from=/etc/passwd ;\n",
        "100%25 real%",
        "\xFF\xFE not text",
        "-rf",
        std::string(255, 'n'),
    };
    std::vector<Item> items;
    for (const std::string& name : names) {
        writeFile(home.files() / name, name);
        items.push_back(itemAt(home.files() / name));
    }
    const auto before = snapshot(home.files());

    const Report trashed = actions::trash(items, forReal());
    REQUIRE(allDone(trashed));
    const auto records = actions::history();
    REQUIRE(records.size() == 1);
    REQUIRE(records[0].files.size() == items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        CHECK(records[0].files[i].path == items[i].file.path);
        CHECK(readFile(records[0].files[i].destination) == names[i]);
    }
    REQUIRE(allDone(actions::undo(trashed.id, forReal())));
    CHECK(snapshot(home.files()) == before);

    const Report apart = actions::quarantine(items, {}, forReal());
    REQUIRE(allDone(apart));
    REQUIRE(allDone(actions::undo(apart.id, forReal())));
    CHECK(snapshot(home.files()) == before);
}

TEST_CASE("lines that make no sense do not count") {
    const Home home;
    const fs::path file = home.files() / "a.txt";
    writeFile(file, "content");
    const Report report = actions::trash({itemAt(file)}, forReal());
    REQUIRE(allDone(report));
    std::string text = readFile(journalOf(home, report.id));
    text += "\n;\n ;\nplan ;\nplan file=0 ;\nplan file=0 way=fly from=/a to=/b ;\nplan file=x way=move ;\n"
            "undo file=0 way=move from=a to=b kind=file number=1 size=1 modified=1 ;\ndone file=0 at=/a ;\n"
            "done file=99999999999999999999999 ;\nnothing file=0 ;\nleft\n\xFF\xFE\nend ;\n";
    writeFile(journalOf(home, report.id), text);

    const auto records = actions::history();
    REQUIRE(records.size() == 1);
    REQUIRE(records[0].files.size() == 1);
    CHECK(records[0].files[0].destination == report.results[0].destination);
    REQUIRE(allDone(actions::undo(report.id, forReal())));
    CHECK(readFile(file) == "content");
}

TEST_CASE("what a later version of the program has written is left alone") {
    const Home home;
    const fs::path file = home.files() / "a.txt";
    writeFile(file, "content");
    const Report report = actions::trash({itemAt(file)}, forReal());
    std::string text = readFile(journalOf(home, report.id));
    text.replace(text.find("version=1"), 9, "version=2");
    writeFile(journalOf(home, report.id), text);

    CHECK(actions::history().empty());
    CHECK(actions::recover().empty());
    CHECK(actions::undo(report.id, forReal()).error == std::errc::not_supported);
    CHECK(readFile(journalOf(home, report.id)) == text);
}

TEST_CASE("nobody else can read the journal, and two do not work on the same operation") {
    const Home home;
    writeFile(home.files() / "a.txt", "content");
    const Report report = actions::trash({itemAt(home.files() / "a.txt")}, forReal());
    REQUIRE(allDone(report));
    const fs::path journal = journalOf(home, report.id);
    CHECK((fs::status(home.journals()).permissions() & fs::perms::mask) == fs::perms::owner_all);
    CHECK((fs::status(journal).permissions() & fs::perms::mask) == (fs::perms::owner_read | fs::perms::owner_write));

    // As if the program that did it had not finished yet
    const std::string text = readFile(journal);
    writeFile(journal, text.substr(0, text.size() - std::string("end ;\n").size()));
    platform::LockedFile other;
    REQUIRE_FALSE(platform::LockedFile::open(journal, other));

    const auto records = actions::history();
    REQUIRE(records.size() == 1);
    CHECK(records[0].running);
    CHECK(actions::recover().empty());
    CHECK(actions::undo(report.id, forReal()).error == std::errc::device_or_resource_busy);

    other = {};
    CHECK_FALSE(actions::history().at(0).running);
    CHECK(actions::recover().size() == 1);
    CHECK(allDone(actions::undo(report.id, forReal())));
}

TEST_CASE("without a journal nothing is done") {
    const Home home;
    setVariable("DISKSENSE_ALLOW_DELETE", "1");
    const fs::path file = home.files() / "a.txt";
    writeFile(file, "content");
    writeFile(home.journals(), "this is in the place of its folder");

    const std::vector<Item> items{itemAt(file)};
    for (const Report& report : {actions::trash(items, forReal()), actions::quarantine(items, home.path(), forReal()),
                                 actions::erase(items, forReal())}) {
        CHECK(report.error);
        CHECK(report.id.empty());
        REQUIRE(report.results.size() == 1);
        CHECK(report.results[0].outcome == Outcome::failed);
        CHECK(report.results[0].error);
    }
    CHECK(readFile(file) == "content");
    CHECK(actions::history().empty());
}

TEST_CASE("without a home there is no trash, and the result says so") {
    const Home home;
    const fs::path file = home.files() / "a.txt";
    writeFile(file, "content");
    const std::vector<Item> items{itemAt(file)};
    unsetVariable("HOME");
    unsetVariable("XDG_DATA_HOME");

    const auto check = [&](const Report& report) {
        REQUIRE(report.results.size() == 1);
        REQUIRE(report.results[0].outcome == Outcome::failed);
        CHECK(report.results[0].reason == Reason::no_home);
        CHECK(report.results[0].error);
        CHECK(report.id.empty());
    };
    // If the simulation went well, the next line would write in the home of whoever runs the tests
    check(actions::trash(items));
    check(actions::trash(items, forReal()));
    CHECK(readFile(file) == "content");
}

TEST_CASE("if the disk fills up half-way, what is done is written and the rest is untouched") {
    const Home home;
    std::vector<Item> items;
    for (int i = 0; i < 200; ++i) {
        const fs::path file = home.files() / (std::to_string(i) + ".txt");
        writeFile(file, std::to_string(i));
        items.push_back(itemAt(file));
    }
    const auto before = snapshot(home.files());
    const Report whole = actions::trash(items, forReal());
    REQUIRE(allDone(whole));
    const rlim_t half = fs::file_size(journalOf(home, whole.id)) / 2;
    REQUIRE(allDone(actions::undo(whole.id, forReal())));

    // No file can be larger than that, and the journal is the only one that grows
    CHECK(inChild([&] {
        signal(SIGXFSZ, SIG_IGN);
        const rlimit limit{half, half};
        if (setrlimit(RLIMIT_FSIZE, &limit) != 0)
            return false;
        const Report report = actions::trash(items, forReal());
        const std::size_t done = count(report.results, Outcome::done);
        return report.error == std::errc::file_too_large && done > 0 && done < items.size() &&
               count(report.results, Outcome::failed) == items.size() - done;
    }));

    CHECK(actions::recover().size() == 1);
    const auto records = actions::history();
    REQUIRE(records.size() == 2);
    for (const auto& file : records[0].files) {
        CHECK(fs::exists(file.path) == (file.state == FileState::left));
        CHECK(fs::exists(file.destination) == (file.state == FileState::done));
    }
    CHECK(allDone(actions::undo(records[0].id, forReal())));
    CHECK(snapshot(home.files()) == before);
}

TEST_CASE("a file that cannot be moved does not stop the rest") {
    if (geteuid() == 0) {
        MESSAGE("the administrator can move everything");
        return;
    }
    const Home home;
    const fs::path shut = home.files() / "shut";
    writeFile(shut / "a.txt", "a");
    writeFile(home.files() / "b.txt", "b");
    const std::vector<Item> items{itemAt(shut / "a.txt"), itemAt(home.files() / "b.txt")};
    fs::permissions(shut, fs::perms::owner_read | fs::perms::owner_exec);

    const Report simulated = actions::trash(items);
    const Report report = actions::trash(items, forReal());
    fs::permissions(shut, fs::perms::owner_all);

    REQUIRE(simulated.results.size() == 2);
    CHECK(simulated.results[0].error == std::errc::permission_denied);
    REQUIRE(report.results.size() == 2);
    CHECK_FALSE(report.error);
    CHECK(report.results[0].outcome == Outcome::failed);
    CHECK(report.results[0].error == std::errc::permission_denied);
    CHECK(report.results[1].outcome == Outcome::done);
    CHECK(readFile(shut / "a.txt") == "a");
    // The note that was written for it is gone
    CHECK(home.trashed().size() == 1);
    CHECK(fs::exists(platform::trash_note(report.results[1].destination)));
    CHECK(std::distance(fs::directory_iterator(home.path() / "data/Trash/info"), fs::directory_iterator()) == 1);
}

TEST_CASE("the folder where the trash is cannot go inside itself") {
    const Home home;
    writeFile(home.files() / "a.txt", "a");
    REQUIRE(allDone(actions::trash({itemAt(home.files() / "a.txt")}, forReal())));
    writeFile(home.path() / "data/settings", "mine");
    const auto before = snapshot(home.path() / "data/Trash");
    const std::vector<Item> items{itemAt(home.path() / "data")};

    for (const Report& report : {actions::trash(items, forReal()), actions::quarantine(items, {}, forReal())}) {
        REQUIRE(report.results.size() == 1);
        CHECK(report.results[0].outcome != Outcome::done);
    }

    CHECK(readFile(home.path() / "data/settings") == "mine");
    CHECK(snapshot(home.path() / "data/Trash") == before);
    CHECK_FALSE(fs::exists(platform::data_folder() / "quarantine"));
}

TEST_CASE("many operations at the same time do not lose any file") {
    const Home home;
    constexpr int kThreads = 8;
    constexpr int kFiles = 400;
    std::vector<std::vector<Item>> items(kThreads);
    for (int thread = 0; thread < kThreads; ++thread) {
        for (int i = 0; i < kFiles; ++i) {
            // The same 40 names in all the folders
            const fs::path file = home.files() / std::to_string(thread) / std::to_string(i / 40) /
                                  ("photo" + std::to_string(i % 40) + ".jpg");
            writeFile(file, std::to_string(thread * kFiles + i));
            items[static_cast<std::size_t>(thread)].push_back(itemAt(file));
        }
    }
    const auto before = snapshot(home.files());

    std::atomic<int> done = 0;
    std::vector<std::string> ids(kThreads);
    const auto inParallel = [&](const std::function<Report(std::size_t)>& work) {
        std::vector<std::thread> threads;
        for (std::size_t thread = 0; thread < kThreads; ++thread) {
            threads.emplace_back([&, thread] {
                const Report report = work(thread);
                ids[thread] = report.id;
                done += report.error ? 0 : static_cast<int>(count(report.results, Outcome::done));
            });
        }
        for (std::thread& thread : threads)
            thread.join();
        return done.exchange(0);
    };

    CHECK(inParallel([&](std::size_t thread) { return actions::trash(items[thread], forReal()); }) == 3200);
    CHECK(home.trashed().size() == 3200);
    CHECK(std::distance(fs::directory_iterator(home.path() / "data/Trash/info"), fs::directory_iterator()) == 3200);
    CHECK(actions::history().size() == kThreads);

    CHECK(inParallel([&](std::size_t thread) { return actions::undo(ids[thread], forReal()); }) == 3200);
    CHECK(snapshot(home.files()) == before);
    CHECK(home.trashed().empty());
}
