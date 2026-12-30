// Somebody else saves a file with the name that an operation is using, just before each call to the system that changes
// something. The operation goes on, and neither that file nor any other can be missing at the end.

#include "tests/unit/actions/scene.h"

using namespace test_support;
using actions::FileState;
using actions::Operation;
using actions::Record;

namespace {

// As an editor does it: the new file replaces in one step whatever has that name
bool save(const Scene& scene, const fs::path& place, const std::string& text) {
    const fs::path fresh = scene.home.path() / "fresh";
    writeFile(fresh, text);
    std::error_code error;
    fs::rename(fresh, place, error);
    fs::remove(fresh);
    return !error;
}

void takeOut(std::multiset<std::string>& texts, const std::string& text) {
    const auto found = texts.find(text);
    REQUIRE(found != texts.end());
    texts.erase(found);
}

// They save it once, or again and again from that moment on
void intrudeEverywhere(const Setting& setting, const std::string& name, bool old_disk, bool insists) {
    int times = 0;
    int point = 1;
    for (bool stopped = true; stopped; ++point) {
        CAPTURE(point);
        CAPTURE(name);
        CAPTURE(insists);
        const Scene scene;
        const Work work = setting(scene);
        const fs::path place = scene.home.path() / name;
        auto expected = scene.texts();
        std::string saved;

        stopped = stopAt(
            point,
            [&] {
                useOldDisk(old_disk);
                work();
            },
            [&] {
                if (!saved.empty() && !insists)
                    return true;
                platform::FileStatus status;
                const bool replaces = !platform::look_at(place, status);
                const std::string replaced = replaces ? readFile(place) : "";
                const std::string text = "from somebody else, " + std::to_string(++times);
                if (save(scene, place, text)) {
                    if (replaces)
                        takeOut(expected, replaced);
                    expected.insert(text);
                    saved = text;
                }
                return true;
            });

        // In the trash nobody else saves files with names of their own. There it is enough that it is not lost.
        if (!saved.empty() && name.starts_with("files/"))
            CHECK(readFile(place) == saved);
        std::set<std::string> waiting;
        for (const Record& record : actions::history()) {
            for (const auto& file : record.files) {
                CHECK(file.state != FileState::interrupted);
                if (file.state == FileState::unclear)
                    waiting.insert(file.destination.filename().string());
                const bool is_erased = record.operation == Operation::erase && file.state == FileState::done;
                if (is_erased && file.path.filename() == "same.txt")
                    takeOut(expected, "same");
            }
        }
        const auto now = scene.texts();
        CHECK(std::includes(now.begin(), now.end(), expected.begin(), expected.end()));
        // If something is waiting next to its place, the journal says where
        for (const auto& [path, content] : scene.everything()) {
            const std::string left = fs::path(path).filename().string();
            if (left.starts_with(".disksense64-"))
                CHECK_MESSAGE(waiting.contains(left), path);
        }
        CHECK(actions::recover().empty());
    }
    CHECK(times > 0);
}

void intrudeEverywhere(const Setting& setting, const std::string& name) {
    for (const bool old_disk : {false, true}) {
        CAPTURE(old_disk);
        intrudeEverywhere(setting, name, old_disk, false);
        intrudeEverywhere(setting, name, old_disk, true);
    }
}

} // namespace

TEST_CASE("somebody saves a file in the place of the one that goes to the trash") {
    intrudeEverywhere(trashSome, "files/same.txt");
    intrudeEverywhere(trashSome, "data/Trash/files/same.txt");
}

TEST_CASE("somebody saves a file in the place of the one that comes back from the trash") {
    intrudeEverywhere(undoing(trashSome), "files/same.txt");
    intrudeEverywhere(restoreOne, "files/new folder/old.txt");
}

TEST_CASE("somebody saves a file in the place of the one that goes to another disk") {
    intrudeEverywhere(quarantineInAnotherDisk, "files/notes.txt");
    intrudeEverywhere(undoing(quarantineInAnotherDisk), "files/notes.txt");
}

TEST_CASE("somebody saves a file in the place of the one that becomes a link") {
    intrudeEverywhere(linkOne, "files/same.txt");
    intrudeEverywhere(linkOne, "files/kept.txt");
}

TEST_CASE("somebody saves a file in the place of the one that stops being a link") {
    intrudeEverywhere(undoing(linkOne), "files/same.txt");
    intrudeEverywhere(undoing(linkOne), "files/kept.txt");
}

TEST_CASE("somebody saves a file in the place of the one that is being deleted") {
    intrudeEverywhere(eraseSome, "files/same.txt");
}
