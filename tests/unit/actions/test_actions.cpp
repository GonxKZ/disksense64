#include "tests/unit/actions/actions_support.h"

#include <set>

using namespace test_support;
using actions::FileState;
using actions::Item;
using actions::Operation;
using actions::Options;
using actions::Outcome;
using actions::Reason;
using actions::Record;
using actions::Report;
using actions::Result;

namespace {

void checkSkipped(const Report& report, Reason reason) {
    CHECK_FALSE(report.error);
    REQUIRE(report.results.size() == 1);
    CHECK(report.results[0].outcome == Outcome::skipped);
    CHECK(report.results[0].reason == reason);
    CHECK_FALSE(report.results[0].error);
    CHECK(report.results[0].freed == 0);
    CHECK_FALSE(actions::explain(reason).empty());
}

const Result& checkDone(const Report& report) {
    CHECK_FALSE(report.error);
    REQUIRE(report.results.size() == 1);
    CHECK(report.results[0].outcome == Outcome::done);
    CHECK(report.results[0].reason == Reason::none);
    CHECK_FALSE(report.results[0].error);
    return report.results[0];
}

Record recordOf(const std::string& id) {
    std::vector<Record> records = actions::history();
    std::erase_if(records, [&](const Record& record) { return record.id != id; });
    REQUIRE(records.size() == 1);
    return records.front();
}

} // namespace

TEST_CASE("nothing changes unless it is asked for") {
    const Home home;
    writeFile(home.files() / "a.txt", "same");
    writeFile(home.files() / "b.txt", "same");
    const auto before = snapshot(home.path());
    const Item item = repeatedItem(home.files() / "b.txt", home.files() / "a.txt");
    setVariable("DISKSENSE_ALLOW_DELETE", "1");

    for (const Report& report : {actions::trash({item}), actions::quarantine({item}, {}), actions::hard_link({item}),
                                 actions::restore({{item.file, home.files() / "c.txt"}}), actions::erase({item})}) {
        REQUIRE(report.results.size() == 1);
        CHECK(report.id.empty());
        CHECK_FALSE(report.error);
        CHECK(report.results[0].outcome == Outcome::skipped);
        CHECK(report.results[0].reason == Reason::simulated);
    }

    CHECK(snapshot(home.path()) == before);
    CHECK(actions::history().empty());
}

TEST_CASE("a simulation says what would happen, also that it would not work") {
    const Home home;
    writeFile(home.files() / "a.txt", std::string(100'000, 'a'));
    writeFile(home.files() / "b.txt", std::string(100'000, 'a'));
    writeFile(home.files() / "c.txt", std::string(100'000, 'c'));
    const auto a = home.files() / "a.txt";
    const auto b = home.files() / "b.txt";
    const auto c = home.files() / "c.txt";

    const Report linked = actions::hard_link({repeatedItem(b, a), repeatedItem(c, a)});
    REQUIRE(linked.results.size() == 2);
    CHECK(linked.results[0].reason == Reason::simulated);
    CHECK(linked.results[0].freed >= 100'000);
    CHECK(linked.results[1].reason == Reason::different);

    // In the same disk, the trash and the quarantine free nothing until they are emptied
    const Report trashed = actions::trash({itemAt(a)});
    REQUIRE(trashed.results.size() == 1);
    CHECK(trashed.results[0].freed == 0);
    CHECK(trashed.results[0].destination.empty());
}

TEST_CASE("what goes to the trash can come back in the same state") {
    const Home home;
    writeFile(home.files() / "notes.txt", "one");
    writeFile(home.files() / "photos/beach.jpg", "two");
    fs::create_directories(home.files() / "empty");
#ifndef _WIN32
    fs::create_symlink("/does/not/exist", home.files() / "link");
#endif
    const auto before = snapshot(home.files());
    std::vector<Item> items;
    for (const auto& entry : fs::directory_iterator(home.files()))
        items.push_back(itemAt(entry.path()));

    const Report report = actions::trash(items, forReal());

    CHECK_FALSE(report.error);
    CHECK(count(report.results, Outcome::done) == items.size());
    CHECK(snapshot(home.files()).empty());
    CHECK(home.trashed().size() == items.size());
    const Record record = recordOf(report.id);
    CHECK(record.operation == Operation::trash);
    CHECK_FALSE(record.running);
    REQUIRE(record.files.size() == items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        CHECK(record.files[i].path == items[i].file.path);
        CHECK(record.files[i].destination == report.results[i].destination);
        CHECK(record.files[i].state == FileState::done);
    }

    const Report undone = actions::undo(report.id, forReal());

    CHECK_FALSE(undone.error);
    CHECK(count(undone.results, Outcome::done) == items.size());
    CHECK(snapshot(home.files()) == before);
    CHECK(home.trashed().empty());
    for (const auto& file : recordOf(report.id).files)
        CHECK(file.state == FileState::undone);
}

TEST_CASE("the trash window can restore what an operation has sent") {
    const Home home;
    writeFile(home.files() / "notes.txt", "one");
    const Report report = actions::trash({itemAt(home.files() / "notes.txt")}, forReal());
    checkDone(report);
    const auto entries = home.trashed();
    REQUIRE(entries.size() == 1);

    CHECK(platform::restore_from_trash(entries[0]));

    CHECK(readFile(home.files() / "notes.txt") == "one");
    // There is nothing left to undo
    checkSkipped(actions::undo(report.id, forReal()), Reason::missing);
    CHECK(readFile(home.files() / "notes.txt") == "one");
}

TEST_CASE("a file that is already in the trash does not go again") {
    const Home home;
    writeFile(home.files() / "notes.txt", "one");
    const fs::path trashed = checkDone(actions::trash({itemAt(home.files() / "notes.txt")}, forReal())).destination;
    checkSkipped(actions::trash({itemAt(trashed)}, forReal()), Reason::in_trash);
    CHECK(readFile(trashed) == "one");
}

TEST_CASE("a quarantine is a folder of its own, where only the person can enter") {
    const Home home;
    writeFile(home.files() / "one/setup.exe", "one");
    writeFile(home.files() / "two/setup.exe", "two");
    const auto before = snapshot(home.files());
    const std::vector<Item> items{itemAt(home.files() / "one/setup.exe"), itemAt(home.files() / "two/setup.exe")};

    for (const fs::path& chosen : {fs::path(), home.path() / "apart"}) {
        const Report report = actions::quarantine(items, chosen, forReal());
        CHECK_FALSE(report.error);
        REQUIRE(count(report.results, Outcome::done) == 2);
        const fs::path own = (chosen.empty() ? platform::data_folder() / "quarantine" : chosen) / report.id;
        CHECK(report.results[0].destination == own / "setup.exe");
        CHECK(report.results[1].destination.parent_path() == own);
        CHECK(readFile(report.results[0].destination) == "one");
        CHECK(readFile(report.results[1].destination) == "two");
#ifndef _WIN32
        CHECK((fs::status(own).permissions() & fs::perms::mask) == fs::perms::owner_all);
#endif

        CHECK(count(actions::undo(report.id, forReal()).results, Outcome::done) == 2);
        CHECK(snapshot(home.files()) == before);
        CHECK_FALSE(fs::exists(own));
    }
}

TEST_CASE("a hard link frees the space of the repeated file, and undoing it gives it back as it was") {
    const Home home;
    const fs::path kept = home.files() / "kept.bin";
    const fs::path file = home.files() / "copy.bin";
    writeFile(kept, std::string(100'000, 'x'));
    writeFile(file, std::string(100'000, 'x'));
    fs::last_write_time(file, fs::last_write_time(file) - std::chrono::hours(48));
    const auto before = snapshot(home.files());

    const Report report = actions::hard_link({repeatedItem(file, kept)}, forReal());

    CHECK(checkDone(report).freed >= 100'000);
    CHECK(fs::equivalent(file, kept));
    CHECK(fs::hard_link_count(kept) == 2);
    CHECK(recordOf(report.id).files.at(0).destination == kept);
    CHECK(fs::exists(kept));

    checkDone(actions::undo(report.id, forReal()));
    CHECK_FALSE(fs::equivalent(file, kept));
    CHECK(snapshot(home.files()) == before);

    writeFile(file, "now they are two");
    CHECK(readFile(kept) == std::string(100'000, 'x'));
}

TEST_CASE("a hard link does not join files that are not the same thing") {
    const Home home;
    const fs::path kept = home.files() / "kept.bin";
    const fs::path file = home.files() / "copy.bin";
    writeFile(kept, "x");
    writeFile(file, "x");

    SUBCASE("they are already the same file") {
        fs::remove(file);
        fs::create_hard_link(kept, file);
        checkSkipped(actions::hard_link({repeatedItem(file, kept)}, forReal()), Reason::same_file);
    }
    SUBCASE("a folder") {
        fs::create_directories(home.files() / "folder");
        checkSkipped(actions::hard_link({repeatedItem(home.files() / "folder", kept)}, forReal()), Reason::not_a_file);
    }
#ifndef _WIN32
    SUBCASE("one of them is private") {
        fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write);
        fs::permissions(kept, fs::perms::owner_read | fs::perms::owner_write | fs::perms::others_read);
        checkSkipped(actions::hard_link({repeatedItem(file, kept)}, forReal()), Reason::other_access);
    }
#endif
    SUBCASE("nobody says which one stays") {
        const Report report = actions::hard_link({itemAt(file)}, forReal());
        REQUIRE(report.results.size() == 1);
        CHECK(report.results[0].outcome == Outcome::failed);
        CHECK(report.results[0].error == std::errc::invalid_argument);
    }
    CHECK(readFile(kept) == "x");
    CHECK(actions::history().empty());
}

TEST_CASE("restoring leaves both files as they were if there is another one in that place") {
    const Home home;
    const fs::path file = home.files() / "thesis.txt";
    writeFile(file, "old draft");
    const Report trashed = actions::trash({itemAt(file)}, forReal());
    const fs::path stored = checkDone(trashed).destination;
    writeFile(file, "six months of work");
    const auto before = snapshot(home.path());

    checkSkipped(actions::restore({{targetAt(stored), file}}, forReal()), Reason::occupied);
    checkSkipped(actions::undo(trashed.id, forReal()), Reason::occupied);

    CHECK(readFile(file) == "six months of work");
    CHECK(readFile(stored) == "old draft");
    auto after = snapshot(home.path());
    std::erase_if(after, [](const auto& each) { return each.first.starts_with("data/disksense64/journal/"); });
    auto expected = before;
    std::erase_if(expected, [](const auto& each) { return each.first.starts_with("data/disksense64/journal/"); });
    CHECK(after == expected);
}

TEST_CASE("if the place is taken, another name can be asked for") {
    const Home home;
    const fs::path file = home.files() / "thesis.txt";
    writeFile(file, "old draft");
    const Report trashed = actions::trash({itemAt(file)}, forReal());
    writeFile(file, "six months of work");
    writeFile(home.files() / "thesis (2).txt", "notes");

    Options options = forReal();
    options.another_name = true;
    const Report undone = actions::undo(trashed.id, options);

    CHECK(checkDone(undone).path == file);
    CHECK(undone.results[0].destination == home.files() / "thesis (3).txt");
    CHECK(readFile(home.files() / "thesis (3).txt") == "old draft");
    CHECK(readFile(home.files() / "thesis (2).txt") == "notes");
    CHECK(readFile(file) == "six months of work");
}

TEST_CASE("restoring brings the folder back, and undoing it leaves the trash as it was") {
    const Home home;
    const fs::path file = home.files() / "work/2026/report.txt";
    writeFile(file, "text");
    const fs::path stored = checkDone(actions::trash({itemAt(file)}, forReal())).destination;
    fs::remove_all(home.files() / "work");
    const auto trash = snapshot(home.path() / "data");

    const Report restored = actions::restore({{targetAt(stored), file}}, forReal());

    CHECK(checkDone(restored).destination == file);
    CHECK(readFile(file) == "text");
    CHECK(home.trashed().empty());

    checkDone(actions::undo(restored.id, forReal()));
    CHECK(snapshot(home.files()).empty());
    auto after = snapshot(home.path() / "data");
    std::erase_if(after, [&](const auto& each) { return !trash.contains(each.first); });
    CHECK(after == trash);
}

TEST_CASE("nothing is deleted for good until somebody allows it") {
    const Home home;
    const fs::path file = home.files() / "a.txt";
    writeFile(file, "content");
    const std::vector<Item> items{itemAt(file)};
    for (const char* value : {"", "0", "todavía no", "tal vez", "no", "y", "t", "yes please"}) {
        CAPTURE(value);
        setVariable("DISKSENSE_ALLOW_DELETE", value);
        checkSkipped(actions::erase(items, forReal()), Reason::safe_mode);
        checkSkipped(actions::erase(items), Reason::safe_mode);
    }
    unsetVariable("DISKSENSE_ALLOW_DELETE");
    checkSkipped(actions::erase(items, forReal()), Reason::safe_mode);
    CHECK(readFile(file) == "content");
    CHECK(actions::history().empty());
}

TEST_CASE("what is deleted for good is gone, and the journal says so") {
    const Home home;
    setVariable("DISKSENSE_ALLOW_DELETE", "yes");
    writeFile(home.files() / "a.bin", std::string(100'000, 'a'));
    writeFile(home.files() / "full/b.txt", "b");
    fs::create_directories(home.files() / "empty");

    const Report report = actions::erase(
        {itemAt(home.files() / "a.bin"), itemAt(home.files() / "full"), itemAt(home.files() / "empty")}, forReal());

    CHECK_FALSE(report.error);
    REQUIRE(report.results.size() == 3);
    CHECK(report.results[0].outcome == Outcome::done);
    CHECK(report.results[0].freed >= 100'000);
    CHECK(report.results[0].destination.empty());
    CHECK(report.results[1].reason == Reason::not_empty);
    CHECK(report.results[2].outcome == Outcome::done);
    CHECK_FALSE(fs::exists(home.files() / "a.bin"));
    CHECK_FALSE(fs::exists(home.files() / "empty"));
    CHECK(readFile(home.files() / "full/b.txt") == "b");

    const Report undone = actions::undo(report.id, forReal());
    REQUIRE(undone.results.size() == 2);
    for (const Result& result : undone.results)
        CHECK(result.reason == Reason::permanent);
}

TEST_CASE("a file that has changed since it was analysed is left alone") {
    const Home home;
    setVariable("DISKSENSE_ALLOW_DELETE", "1");
    const fs::path file = home.files() / "a.txt";
    const fs::path kept = home.files() / "kept.txt";
    writeFile(file, "same");
    writeFile(kept, "same");
    const Item item = repeatedItem(file, kept);
    Reason expected = Reason::changed;

    SUBCASE("longer") { writeFile(file, "same and more"); }
    SUBCASE("with the same size and another date") {
        writeFile(file, "SAME");
        fs::last_write_time(file, fs::last_write_time(kept) + std::chrono::seconds(5));
    }
    SUBCASE("it is another file with the same size and date") {
        const auto date = fs::last_write_time(file);
        writeFile(home.files() / "new", "SAME");
        fs::rename(home.files() / "new", file);
        fs::last_write_time(file, date);
    }
    SUBCASE("it is a folder now") {
        fs::remove(file);
        fs::create_directories(file);
    }
    SUBCASE("it is gone") {
        fs::remove(file);
        expected = Reason::missing;
    }
    SUBCASE("its folder is gone") {
        fs::remove(file);
        fs::remove(kept);
        fs::remove(home.files());
        expected = Reason::missing;
    }
    const auto before = snapshot(home.path());

    for (const Report& report : {actions::trash({item}, forReal()), actions::quarantine({item}, {}, forReal()),
                                 actions::hard_link({item}, forReal()), actions::erase({item}, forReal()),
                                 actions::restore({{item.file, home.files() / "other"}}, forReal())})
        checkSkipped(report, expected);

    CHECK(snapshot(home.path()) == before);
}

TEST_CASE("a repeated file only goes if the one that stays has the same content at that moment") {
    const Home home;
    setVariable("DISKSENSE_ALLOW_DELETE", "1");
    const fs::path file = home.files() / "a.txt";
    const fs::path kept = home.files() / "kept.txt";
    writeFile(file, "same");
    writeFile(kept, "same");
    Item item = repeatedItem(file, kept);
    Reason expected = Reason::kept_changed;

    SUBCASE("it is gone") { fs::remove(kept); }
    SUBCASE("somebody has written in it") { writeFile(kept, "something else"); }
    SUBCASE("they were never the same") {
        writeFile(kept, "SAME");
        item = repeatedItem(file, kept);
        expected = Reason::different;
    }

    for (const Report& report : {actions::trash({item}, forReal()), actions::quarantine({item}, {}, forReal()),
                                 actions::hard_link({item}, forReal()), actions::erase({item}, forReal())}) {
        REQUIRE(report.results.size() == 1);
        CHECK(report.results[0].outcome == Outcome::skipped);
        CHECK(report.results[0].reason == expected);
    }
    CHECK(readFile(file) == "same");
}

TEST_CASE("two files that point at each other do not both go") {
    const Home home;
    const fs::path a = home.files() / "a.txt";
    const fs::path b = home.files() / "b.txt";
    writeFile(a, "same");
    writeFile(b, "same");

    const Report report = actions::trash({repeatedItem(a, b), repeatedItem(b, a)}, forReal());

    REQUIRE(report.results.size() == 2);
    CHECK(report.results[0].outcome == Outcome::done);
    CHECK(report.results[1].reason == Reason::kept_changed);
    CHECK(readFile(b) == "same");
}

TEST_CASE("it can be stopped between two files, and what is done can be undone") {
    const Home home;
    std::vector<Item> items;
    for (int i = 0; i < 100; ++i) {
        const fs::path file = home.files() / (std::to_string(i) + ".txt");
        writeFile(file, std::to_string(i));
        items.push_back(itemAt(file));
    }
    const auto before = snapshot(home.files());
    Options options = forReal();
    int seen = 0;
    options.progress = [&](const Result&) { return ++seen < 3; };

    const Report report = actions::trash(items, options);

    CHECK(seen == 3);
    CHECK_FALSE(report.error);
    REQUIRE(report.results.size() == items.size());
    CHECK(count(report.results, Outcome::done) == 3);
    for (std::size_t i = 3; i < items.size(); ++i) {
        CHECK(report.results[i].reason == Reason::cancelled);
        CHECK(fs::exists(items[i].file.path));
    }
    CHECK(recordOf(report.id).files.size() == items.size());
    CHECK(actions::undo(report.id, forReal()).results.size() == 3);
    CHECK(snapshot(home.files()) == before);
}

TEST_CASE("the journal has the whole path of each file, also of what was skipped") {
    const Home home;
    writeFile(home.files() / "a.txt", "a");
    const fs::path before = fs::current_path();
    fs::current_path(home.files());
    const Report report = actions::trash({itemAt("a.txt"), {{"missing.txt", {}}, {}}}, forReal());
    fs::current_path(before);

    const Record record = recordOf(report.id);
    REQUIRE(record.files.size() == 2);
    CHECK(record.files[0].path == home.files() / "a.txt");
    CHECK(record.files[1].path == home.files() / "missing.txt");
    CHECK(record.files[1].state == FileState::left);
}

TEST_CASE("undoing twice does nothing the second time") {
    const Home home;
    writeFile(home.files() / "a.txt", "a");
    const Report report = actions::trash({itemAt(home.files() / "a.txt")}, forReal());
    checkDone(actions::undo(report.id, forReal()));
    const auto before = snapshot(home.path());

    const Report again = actions::undo(report.id, forReal());

    CHECK_FALSE(again.error);
    CHECK(again.results.empty());
    CHECK(snapshot(home.path()) == before);
}

TEST_CASE("what somebody has written since then is not undone") {
    const Home home;
    const fs::path file = home.files() / "a.txt";
    writeFile(file, "a");
    const Report report = actions::quarantine({itemAt(file)}, {}, forReal());
    const fs::path stored = checkDone(report).destination;
    writeFile(stored, "something longer");
    checkSkipped(actions::undo(report.id, forReal()), Reason::changed);
    CHECK(readFile(stored) == "something longer");
    CHECK_FALSE(fs::exists(file));
    CHECK(recordOf(report.id).files.at(0).state == FileState::done);
}

TEST_CASE("an identifier cannot lead out of the journal") {
    const Home home;
    writeFile(home.path() / "data/other.txt", "journal version=1 operation=trash started=1 ;\n");
    for (const char* id : {"", "..", "../../other", "/etc/passwd", "20260101-000000-00000000", "a b"}) {
        CAPTURE(id);
        const Report report = actions::undo(id, forReal());
        CHECK(report.error);
        CHECK(report.results.empty());
    }
}

TEST_CASE("every identifier is another one, and the last operation goes first") {
    const Home home;
    std::set<std::string> ids;
    std::string last;
    for (int i = 0; i < 5; ++i) {
        writeFile(home.files() / "a.txt", std::to_string(i));
        last = actions::trash({itemAt(home.files() / "a.txt")}, forReal()).id;
        ids.insert(last);
    }
    CHECK(ids.size() == 5);
    const auto records = actions::history();
    REQUIRE(records.size() == 5);
    CHECK(records[0].id == last);
}

TEST_CASE("every reason has its sentence") {
    std::set<std::string_view> sentences;
    const int last = static_cast<int>(Reason::cancelled);
    for (int reason = 1; reason <= last; ++reason)
        sentences.insert(actions::explain(static_cast<Reason>(reason)));
    CHECK(sentences.size() == static_cast<std::size_t>(last));
    CHECK_FALSE(sentences.contains(""));
    CHECK(actions::explain(Reason::none).empty());
}
