#ifndef TESTS_UNIT_ACTIONS_ACTIONS_SUPPORT_H
#define TESTS_UNIT_ACTIONS_ACTIONS_SUPPORT_H

#include <doctest/doctest.h>

#include "core/actions/actions.h"
#include "platform/util/paths.h"
#include "platform/util/trash.h"
#include "tests/support/test_support.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace test_support {

namespace fs = std::filesystem;

// Each test has a home of its own, with its trash and its journal, and deleting for good is off
class Home {
public:
    Home() {
        setVariable("HOME", path().string());
        setVariable("XDG_DATA_HOME", (path() / "data").string());
        unsetVariable("DISKSENSE_ALLOW_DELETE");
        fs::create_directories(files());
    }

    const fs::path& path() const { return m_folder.path(); }
    fs::path files() const { return path() / "files"; }
    fs::path journals() const { return platform::data_folder() / "journal"; }
    // The rest of the list belongs to whoever runs the tests: it has what there is in the trash of the other disks
    std::vector<platform::TrashEntry> trashed() const {
        std::vector<platform::TrashEntry> entries = platform::list_trash();
        const std::string own = platform::path_to_utf8(path());
        std::erase_if(entries, [&](const auto& entry) { return !entry.trashed_path.starts_with(own); });
        return entries;
    }

private:
    TemporaryFolder m_folder;
};

inline platform::FileIdentity identityOf(const fs::path& path) {
    platform::FileStatus status;
    REQUIRE_FALSE(platform::look_at(path, status));
    return status.identity;
}

inline actions::Target targetAt(const fs::path& path) { return {path, identityOf(path)}; }

inline actions::Item itemAt(const fs::path& path) { return {targetAt(path), {}}; }

inline actions::Item repeatedItem(const fs::path& path, const fs::path& kept) {
    return {targetAt(path), targetAt(kept)};
}

inline actions::Options forReal() {
    actions::Options options;
    options.simulate = false;
    return options;
}

// All that a person could miss below a folder: names, kinds, content, dates, permissions and where the links point
inline std::map<std::string, std::string> snapshot(const fs::path& root) {
    std::map<std::string, std::string> tree;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        platform::FileStatus status;
        REQUIRE_FALSE(platform::look_at(entry.path(), status));
        std::ostringstream text;
        text << static_cast<int>(status.kind) << ' ' << std::oct << status.permissions << std::dec << ' ';
        // Whatever happens inside a folder changes its date, and in a note of the trash only its text matters
        if (status.kind != platform::FileKind::folder && entry.path().extension() != ".trashinfo")
            text << status.identity.modified << ' ';
        if (status.kind == platform::FileKind::link)
            text << fs::read_symlink(entry.path()).string();
        else if (status.kind == platform::FileKind::file)
            text << readFile(entry.path());
        tree[platform::path_to_utf8(entry.path().lexically_relative(root))] = text.str();
    }
    return tree;
}

inline std::size_t count(const std::vector<actions::Result>& results, actions::Outcome outcome) {
    return static_cast<std::size_t>(std::count_if(
        results.begin(), results.end(), [=](const actions::Result& each) { return each.outcome == outcome; }));
}

} // namespace test_support

#endif // TESTS_UNIT_ACTIONS_ACTIONS_SUPPORT_H
