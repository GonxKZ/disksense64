#ifndef TESTS_UNIT_ACTIONS_SCENE_H
#define TESTS_UNIT_ACTIONS_SCENE_H

#include "tests/unit/actions/linux_support.h"
#include "tests/unit/platform/cut_process.h"
#include "tests/unit/platform/old_disk.h"

#include <set>

namespace test_support {

using actions::Item;
using actions::Outcome;
using actions::Report;
using Tree = std::map<std::string, std::string>;

// From now on, nobody waits until the disk has the data. These tests kill a program and not the computer, so they lose
// nothing that was already written, and waiting would take most of their time.
inline bool stopWaitingForDisk() {
    return filterCalls({
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_fsync, 1, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_fdatasync, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    });
}

// What a person has in two disks before an operation, and the operation
class Scene {
public:
    Scene() {
        static const bool ready = stopWaitingForDisk();
        REQUIRE(ready);
        writeFile(home.files() / "kept.txt", "same");
        writeFile(home.files() / "same.txt", "same");
        writeFile(home.files() / "notes.txt", "notes");
        fs::create_symlink("notes.txt", home.files() / "link");
        writeFile(home.files() / "folder/inside.txt", "inside");
        fs::create_directory(home.files() / "empty");
        fs::last_write_time(home.files() / "same.txt", fs::file_time_type::clock::now() - std::chrono::hours(48));
        // So the folders of the trash are there from the beginning
        writeFile(home.files() / "old.txt", "old");
        REQUIRE(platform::move_to_trash((home.files() / "old.txt").string()));
    }

    // All that the person has, without what the program writes for itself
    Tree everything() const {
        Tree tree = snapshot(home.path());
        const std::string own = "data/disksense64";
        std::erase_if(tree,
                      [&](const auto& each) { return each.first == own || each.first.starts_with(own + "/journal"); });
        for (const auto& [name, content] : snapshot(disk.path()))
            tree["other disk/" + name] = content;
        return tree;
    }

    // What there is in all the files of the person, wherever they are now
    std::multiset<std::string> texts() const {
        std::multiset<std::string> all;
        for (const fs::path& root : {home.files(), home.path() / "data", disk.path()}) {
            for (const auto& entry : fs::recursive_directory_iterator(root)) {
                const bool is_ours =
                    entry.path().parent_path() == home.journals() || entry.path().extension() == ".trashinfo";
                if (entry.is_regular_file() && !entry.is_symlink() && !is_ours)
                    all.insert(readFile(entry.path()));
            }
        }
        return all;
    }

    Home home;
    OtherDisk disk;
};

// What still has a hidden name although the journal does not say that something is waiting there
inline std::set<std::string> forgotten(const Scene& scene) {
    std::set<std::string> names;
    for (const auto& [path, content] : scene.everything()) {
        const std::string name = fs::path(path).filename().string();
        if (name.starts_with(".disksense64-"))
            names.insert(name);
    }
    for (const actions::Record& record : actions::history()) {
        for (const actions::RecordedFile& file : record.files) {
            if (file.state == actions::FileState::unclear)
                names.erase(file.destination.filename().string());
        }
    }
    return names;
}

using Work = std::function<Report()>;
// Leaves the scene ready and returns what has to be stopped
using Setting = std::function<Work(const Scene&)>;

inline Work trashSome(const Scene& scene) {
    const std::vector<Item> items{
        repeatedItem(scene.home.files() / "same.txt", scene.home.files() / "kept.txt"),
        itemAt(scene.home.files() / "link"),
        itemAt(scene.home.files() / "folder"),
    };
    return [items] { return actions::trash(items, forReal()); };
}

inline Work quarantineSome(const Scene& scene) {
    const std::vector<Item> items{itemAt(scene.home.files() / "notes.txt"), itemAt(scene.home.files() / "folder")};
    return [items] { return actions::quarantine(items, {}, forReal()); };
}

inline Work quarantineInAnotherDisk(const Scene& scene) {
    const std::vector<Item> items{
        itemAt(scene.home.files() / "notes.txt"),
        itemAt(scene.home.files() / "link"),
        itemAt(scene.home.files() / "empty"),
    };
    const fs::path place = scene.disk.path() / "apart";
    return [items, place] { return actions::quarantine(items, place, forReal()); };
}

inline Work linkOne(const Scene& scene) {
    const std::vector<Item> items{repeatedItem(scene.home.files() / "same.txt", scene.home.files() / "kept.txt")};
    return [items] { return actions::hard_link(items, forReal()); };
}

inline Work restoreOne(const Scene& scene) {
    const fs::path stored = scene.home.trashed().at(0).trashed_path;
    const fs::path place = scene.home.files() / "new folder/old.txt";
    return [target = targetAt(stored), place] { return actions::restore({{target, place}}, forReal()); };
}

inline Work restoreInAnotherDisk(const Scene& scene) {
    const fs::path stored = scene.home.trashed().at(0).trashed_path;
    const fs::path place = scene.disk.path() / "old.txt";
    return [target = targetAt(stored), place] { return actions::restore({{target, place}}, forReal()); };
}

inline Work eraseSome(const Scene& scene) {
    const std::vector<Item> items{itemAt(scene.home.files() / "same.txt"), itemAt(scene.home.files() / "link")};
    setVariable("DISKSENSE_ALLOW_DELETE", "1");
    return [items] { return actions::erase(items, forReal()); };
}

inline Setting undoing(const Setting& before) {
    return [before](const Scene& scene) -> Work {
        const Report report = before(scene)();
        REQUIRE(count(report.results, Outcome::done) == report.results.size());
        return [id = report.id] { return actions::undo(id, forReal()); };
    };
}

inline void useOldDisk(bool old) {
    if (old && !pretendOldDisk())
        _exit(1);
}

} // namespace test_support

#endif // TESTS_UNIT_ACTIONS_SCENE_H
