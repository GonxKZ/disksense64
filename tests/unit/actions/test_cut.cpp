// Every operation is killed just before each call to the system that changes something, and so is the program that
// starts again and has to put things in order.

#include "tests/unit/actions/scene.h"

#include <fstream>

using namespace test_support;
using actions::FileState;
using actions::Operation;
using actions::Outcome;
using actions::Record;
using actions::Report;

namespace {

// The journal says what there is in the disk, and there is nothing half-way
void checkJournal(const Scene& scene) {
    for (const Record& record : actions::history()) {
        CHECK_FALSE(record.running);
        for (const auto& file : record.files) {
            CAPTURE(file.path);
            platform::FileStatus status;
            const bool is_in_its_place = !platform::look_at(file.path, status);
            if (file.state == FileState::done) {
                CHECK(is_in_its_place == (record.operation == Operation::hard_link));
                if (record.operation == Operation::hard_link)
                    CHECK(fs::equivalent(file.path, file.destination));
                else if (record.operation != Operation::erase)
                    CHECK_FALSE(platform::look_at(file.destination, status));
            } else {
                CHECK((file.state == FileState::left || file.state == FileState::undone));
                CHECK(is_in_its_place);
                if (record.operation == Operation::hard_link)
                    CHECK(fs::hard_link_count(file.path) == 1);
            }
        }
    }
    for (const auto& [name, content] : scene.everything())
        CHECK_MESSAGE(name.find(".disksense64-") == std::string::npos, name);
}

void undoAll() {
    for (const Record& record : actions::history()) {
        const Report report = actions::undo(record.id, forReal());
        CHECK_FALSE(report.error);
        CHECK(count(report.results, Outcome::done) == report.results.size());
    }
}

void cutEverywhere(const Setting& setting, bool old_disk) {
    int point = 1;
    for (bool cut = true; cut; ++point) {
        CAPTURE(point);
        Scene scene;
        const Tree initial = scene.everything();
        const Work work = setting(scene);
        const auto texts = scene.texts();

        cut = cutAt(point, [&] {
            useOldDisk(old_disk);
            work();
        });
        // The program starts again, and it is cut there too, each time a little later
        int again = 1;
        while (cutAt(again, [&] {
            useOldDisk(old_disk);
            actions::recover();
        }))
            ++again;
        CHECK(actions::recover().empty());

        checkJournal(scene);
        CHECK(scene.texts() == texts);
        undoAll();
        CHECK(scene.everything() == initial);
    }
    // There were steps to cut
    CHECK(point > 8);
}

// If the file is in its place after the cut, a person goes on working with it before the program starts again
void editAfterEachCut(const Setting& setting, const std::string& name, bool old_disk) {
    int edited = 0;
    int point = 1;
    for (bool cut = true; cut; ++point) {
        CAPTURE(point);
        const Scene scene;
        const Work work = setting(scene);
        cut = cutAt(point, [&] {
            useOldDisk(old_disk);
            work();
        });
        const fs::path file = scene.home.files() / name;
        const bool is_there = fs::exists(file);
        if (is_there) {
            std::ofstream(file, std::ios::app) << " and more";
            ++edited;
        }
        const std::string text = is_there ? readFile(file) : "";

        const auto recover = [&] {
            useOldDisk(old_disk);
            actions::recover();
        };
        REQUIRE_FALSE(cutAt(1000, recover));

        if (is_there)
            CHECK(readFile(file) == text);
        else
            CHECK(scene.texts().contains(name.starts_with("notes") ? "notes" : "same"));
    }
    CHECK(edited > 0);
}

} // namespace

TEST_CASE("trash: it can be cut at any step") {
    SUBCASE("in a disk of today") { cutEverywhere(trashSome, false); }
    SUBCASE("in an old disk") { cutEverywhere(trashSome, true); }
}

TEST_CASE("undoing the trash: it can be cut at any step") {
    SUBCASE("in a disk of today") { cutEverywhere(undoing(trashSome), false); }
    SUBCASE("in an old disk") { cutEverywhere(undoing(trashSome), true); }
}

TEST_CASE("quarantine: it can be cut at any step") {
    SUBCASE("in the same disk") { cutEverywhere(quarantineSome, false); }
    SUBCASE("in another disk") { cutEverywhere(quarantineInAnotherDisk, false); }
    SUBCASE("in another disk, both old") { cutEverywhere(quarantineInAnotherDisk, true); }
}

TEST_CASE("undoing a quarantine: it can be cut at any step") {
    SUBCASE("in the same disk") { cutEverywhere(undoing(quarantineSome), false); }
    SUBCASE("in another disk") { cutEverywhere(undoing(quarantineInAnotherDisk), false); }
    SUBCASE("in another disk, both old") { cutEverywhere(undoing(quarantineInAnotherDisk), true); }
}

TEST_CASE("hard link: it can be cut at any step") {
    SUBCASE("in a disk of today") { cutEverywhere(linkOne, false); }
    SUBCASE("in an old disk") { cutEverywhere(linkOne, true); }
}

TEST_CASE("undoing a hard link: it can be cut at any step") {
    SUBCASE("in a disk of today") { cutEverywhere(undoing(linkOne), false); }
    SUBCASE("in an old disk") { cutEverywhere(undoing(linkOne), true); }
}

TEST_CASE("restore: it can be cut at any step") {
    SUBCASE("in the same disk") { cutEverywhere(restoreOne, false); }
    SUBCASE("in another disk") { cutEverywhere(restoreInAnotherDisk, false); }
    SUBCASE("in another disk, both old") { cutEverywhere(restoreInAnotherDisk, true); }
}

TEST_CASE("undoing a restore: it can be cut at any step") {
    SUBCASE("in the same disk") { cutEverywhere(undoing(restoreOne), false); }
    SUBCASE("in another disk") { cutEverywhere(undoing(restoreInAnotherDisk), false); }
}

TEST_CASE("what a person writes in a file after a cut stays where it is") {
    for (const bool old_disk : {false, true}) {
        CAPTURE(old_disk);
        editAfterEachCut(trashSome, "same.txt", old_disk);
        editAfterEachCut(undoing(trashSome), "same.txt", old_disk);
        editAfterEachCut(quarantineInAnotherDisk, "notes.txt", old_disk);
        editAfterEachCut(undoing(quarantineInAnotherDisk), "notes.txt", old_disk);
        editAfterEachCut(linkOne, "same.txt", old_disk);
        editAfterEachCut(undoing(linkOne), "same.txt", old_disk);
    }
}

TEST_CASE("erase: it can be cut at any step, and only what the journal says is missing") {
    for (const bool old_disk : {false, true}) {
        int point = 1;
        for (bool cut = true; cut; ++point) {
            CAPTURE(point);
            CAPTURE(old_disk);
            Scene scene;
            Tree expected = scene.everything();
            const Work work = eraseSome(scene);
            cut = cutAt(point, [&] {
                useOldDisk(old_disk);
                work();
            });
            int again = 1;
            while (cutAt(again, [&] {
                useOldDisk(old_disk);
                actions::recover();
            }))
                ++again;

            checkJournal(scene);
            for (const Record& record : actions::history()) {
                for (const auto& file : record.files) {
                    if (file.state == FileState::done)
                        expected.erase(file.path.lexically_relative(scene.home.path()).string());
                }
            }
            CHECK(scene.everything() == expected);
        }
        CHECK(point > 8);
    }
}

TEST_CASE("a journal that was cut at any letter does not make up anything") {
    const Scene scene;
    const fs::path file = scene.home.files() / "notes.txt";
    const Report report = actions::trash({itemAt(file)}, forReal());
    REQUIRE(count(report.results, Outcome::done) == 1);
    const fs::path stored = report.results[0].destination;
    const std::size_t trashed = scene.home.trashed().size();
    const fs::path journal = scene.home.journals() / (report.id + ".txt");
    const std::string whole = readFile(journal);
    const std::size_t header = whole.find('\n') + 1;
    const std::size_t plan = whole.find('\n', header) + 1;
    const std::size_t outcome = whole.find('\n', plan) + 1;
    REQUIRE(whole.substr(header, 5) == "plan ");
    REQUIRE(whole.substr(plan, 5) == "done ");
    REQUIRE(whole.substr(outcome) == "end ;\n");

    for (std::size_t size = 0; size < whole.size(); ++size) {
        CAPTURE(whole.substr(0, size));
        writeFile(journal, whole.substr(0, size));
        const bool recovers = size % 2 == 0;
        if (recovers)
            actions::recover();
        // A line is whole with its last letter, even without the break
        const auto records = actions::history();
        if (size + 1 < header) {
            CHECK(records.empty());
        } else {
            REQUIRE(records.size() == 1);
            CHECK(records[0].files.size() == (size + 1 < plan ? 0 : 1));
            for (const auto& each : records[0].files) {
                CHECK(each.path == file);
                CHECK(each.destination == stored);
                const bool is_known = recovers || size + 1 >= outcome;
                CHECK(each.state == (is_known ? FileState::done : FileState::interrupted));
            }
        }
        REQUIRE(readFile(stored) == "notes");
        REQUIRE_FALSE(fs::exists(file));
        REQUIRE(scene.home.trashed().size() == trashed);
    }

    writeFile(journal, whole.substr(0, plan));
    CHECK(count(actions::undo(report.id, forReal()).results, Outcome::done) == 1);
    CHECK(readFile(file) == "notes");
}
