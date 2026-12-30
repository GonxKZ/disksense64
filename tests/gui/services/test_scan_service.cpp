#include <doctest/doctest.h>

#include <algorithm>
#include <tuple>
#include <utility>

#include <QSignalSpy>
#include <QTest>

#include "services/preferences.h"
#include "services/scan_service.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;
using Outcome = ScanSummary::Outcome;

namespace {

// The service with a data folder and settings of its own, and a folder with files to scan
struct Scene {
    test_support::TemporaryFolder folder;
    fs::path files = folder.path() / "files";
    Preferences preferences{QString::fromStdString((folder.path() / "settings.conf").string())};
    ScanService scan{folder.path() / "data", preferences};
    QSignalSpy started{&scan, &ScanService::started};
    QSignalSpy finished{&scan, &ScanService::finished};

    ScanRequest request(const fs::path& path) const { return {QString::fromStdString(path.string()), "test"}; }

    ScanSummary end(qsizetype which = 0) {
        REQUIRE(QTest::qWaitFor([&] { return finished.count() > which; }, 60000));
        return finished.at(which).first().value<ScanSummary>();
    }

    // The files that the index knows of, without the folder where they all are
    std::vector<std::string> index() const {
        std::vector<std::string> paths;
        for (const FileEntry& entry : scan.lastResult().index().all())
            paths.push_back(fs::relative(entry.fullPath, folder.path()).generic_string());
        std::sort(paths.begin(), paths.end());
        return paths;
    }
};

// Reading it takes seconds, because it asks for the hash of files that say they are big. They take up nothing.
//
// They are many and not very big, because the first one has to be read soon in a slow computer too
constexpr int slowFiles = 512;
ScanRequest slowRequest(const Scene& scene) {
    const fs::path slow = scene.folder.path() / "slow";
    for (int i = 0; i < slowFiles; ++i) {
        const fs::path file = slow / (std::to_string(i) + ".bin");
        test_support::writeFile(file, "");
        fs::resize_file(file, 8 << 20);
    }
    ScanRequest request = scene.request(slow);
    request.options.computeFullHash = true;
    return request;
}

} // namespace

TEST_CASE("a finished scan says how many files there are and how much they take up") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", std::string(1000, 'a'));
    test_support::writeFile(scene.files / "sub" / "two.bin", std::string(500, 'b'));
    const LastResult& last = scene.scan.lastResult();
    CHECK_FALSE(last.summary());
    const QSignalSpy changes(&last, &LastResult::changed);

    REQUIRE(scene.scan.start(scene.request(scene.files)));
    CHECK(scene.scan.state() == ScanService::State::Scanning);
    CHECK(scene.started.count() == 1);
    const ScanSummary summary = scene.end();

    CHECK(summary.outcome == Outcome::Finished);
    CHECK(summary.folder.toStdString() == scene.files.string());
    CHECK(summary.requester == "test");
    CHECK(summary.files == 2);
    CHECK(summary.bytes == 1500);
    CHECK(summary.error.isEmpty());
    CHECK(scene.scan.state() == ScanService::State::Idle);
    CHECK(scene.index() == std::vector<std::string>{"files/one.bin", "files/sub/two.bin"});
    CHECK(changes.count() == 1);
    CHECK(last.summary().value_or(ScanSummary()).files == 2);
}

TEST_CASE("a cancelled scan says that it is cancelled, and not that it has finished") {
    Scene scene;
    const ScanRequest slow = slowRequest(scene);
    QSignalSpy progress(&scene.scan, &ScanService::progressed);
    REQUIRE(scene.scan.start(slow));
    REQUIRE(QTest::qWaitFor([&] { return !progress.isEmpty() && progress.last().first().toULongLong() > 0; }, 60000));

    scene.scan.cancel();
    CHECK(scene.scan.state() == ScanService::State::Cancelling);
    const ScanSummary summary = scene.end();

    CHECK(summary.outcome == Outcome::Cancelled);
    CHECK(summary.files > 0);
    CHECK(summary.files < slowFiles);
    CHECK(scene.scan.state() == ScanService::State::Idle);
}

TEST_CASE("a scan cancelled before it begins to read ends too") {
    // The scanner forgets an order to stop that arrives this early
    Scene scene;
    const ScanRequest slow = slowRequest(scene);
    for (int i = 0; i < 20; ++i) {
        REQUIRE(scene.scan.start(slow));
        scene.scan.cancel();
        CHECK(scene.end(i).outcome == Outcome::Cancelled);
    }
}

TEST_CASE("scanning again right after cancelling, before the first scan has stopped, reads every file") {
    Scene scene;
    for (int i = 0; i < 40; ++i)
        test_support::writeFile(scene.files / std::to_string(i), "mine");
    REQUIRE(scene.scan.start(slowRequest(scene)));
    QTest::qWait(50);

    scene.scan.cancel();
    REQUIRE(scene.scan.state() == ScanService::State::Cancelling);
    REQUIRE(scene.scan.start(scene.request(scene.files)));

    CHECK(scene.end(0).outcome == Outcome::Cancelled);
    const ScanSummary second = scene.end(1);
    CHECK(second.outcome == Outcome::Finished);
    CHECK(second.folder.toStdString() == scene.files.string());
    CHECK(second.files == 40);
    CHECK(scene.started.count() == 2);
}

TEST_CASE("cancelling twice gives up the scan that waits too") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    REQUIRE(scene.scan.start(slowRequest(scene)));
    scene.scan.cancel();
    REQUIRE(scene.scan.start(scene.request(scene.files)));
    CHECK_FALSE(scene.scan.start(scene.request(scene.files)));

    scene.scan.cancel();

    CHECK(scene.end().outcome == Outcome::Cancelled);
    CHECK(scene.scan.state() == ScanService::State::Idle);
    CHECK(scene.started.count() == 1);
}

TEST_CASE("a scan that is asked for on hearing that another one has ended begins when everybody has heard it") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    bool asked = false;
    const auto askOnce = [&] {
        if (scene.scan.state() == ScanService::State::Idle && !std::exchange(asked, true))
            CHECK(scene.scan.start(scene.request(scene.files)));
    };
    std::string expected = "started finished started finished idle ";
    SUBCASE("in the result") { QObject::connect(&scene.scan.lastResult(), &LastResult::changed, askOnce); }
    SUBCASE("in the summary") { QObject::connect(&scene.scan, &ScanService::finished, askOnce); }
    SUBCASE("in the state") {
        QObject::connect(&scene.scan, &ScanService::stateChanged, askOnce);
        expected = "started finished idle started finished idle ";
    }

    // Each signal goes first to the one above, and then to these
    std::string heard;
    QObject::connect(&scene.scan, &ScanService::started, [&] { heard += "started "; });
    QObject::connect(&scene.scan, &ScanService::finished, [&] { heard += "finished "; });
    QObject::connect(&scene.scan, &ScanService::stateChanged, [&](ScanService::State state) {
        if (state == ScanService::State::Idle)
            heard += "idle ";
    });
    REQUIRE(scene.scan.start(scene.request(scene.files)));
    scene.end(1);

    CHECK(heard == expected);
}

TEST_CASE("a second scan does not disturb the one in progress") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    const ScanRequest slow = slowRequest(scene);
    REQUIRE(scene.scan.start(slow));

    CHECK_FALSE(scene.scan.start(scene.request(scene.files)));

    CHECK(scene.scan.state() == ScanService::State::Scanning);
    CHECK(scene.started.count() == 1);
    scene.scan.cancel();
    CHECK(scene.end().folder == slow.folder);
}

TEST_CASE("the service waits for the scan in progress when it goes") {
    // With AddressSanitizer, this fails if the scan goes on without the index
    for (int i = 0; i < 20; ++i) {
        Scene scene;
        REQUIRE(scene.scan.start(slowRequest(scene)));
        QTest::qWait(i);
        if (i % 2 == 0) {
            scene.scan.cancel();
            REQUIRE(scene.scan.start(slowRequest(scene)));
        }
    }
}

TEST_CASE("a folder that cannot be opened is an error, and not an empty folder") {
    Scene scene;
    test_support::writeFile(scene.files, "this is a file");

    for (const fs::path& path : {scene.folder.path() / "missing", scene.files}) {
        CAPTURE(path);
        REQUIRE(scene.scan.start(scene.request(path)));
        const ScanSummary summary = scene.end(scene.finished.count());
        CHECK(summary.outcome == Outcome::Failed);
        CHECK_FALSE(summary.error.isEmpty());
        CHECK(summary.files == 0);
    }
}

TEST_CASE("the index only has the files that the settings let in") {
    Scene scene;
    test_support::writeFile(scene.files / "big.jpg", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "BIG.JPG", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "small.jpg", std::string(500, 'a'));
    test_support::writeFile(scene.files / "huge.jpg", std::string(9000, 'a'));
    test_support::writeFile(scene.files / "big.txt", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "no type", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "private" / "big.jpg", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "private photos" / "big.jpg", std::string(3000, 'a'));
    scene.preferences.setScanFilters(
        {{QString::fromStdString((scene.files / "private").string())}, {".jpg"}, 1000, 5000});

    ScanRequest request = scene.request(scene.files);
    request.options.includeExtensions = {".txt"}; // The settings win
    REQUIRE(scene.scan.start(request));

    CHECK(scene.end().files == 3);
    CHECK(scene.index() == std::vector<std::string>{"files/BIG.JPG", "files/big.jpg", "files/private photos/big.jpg"});
}

TEST_CASE("a scan says whether the settings may have left files out of it") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");
    const QString files = QString::fromStdString(scene.files.string());
    const QString parent = QString::fromStdString(scene.folder.path().string());
    const std::vector<std::tuple<const char*, ScanFilters, bool>> cases = {
        {"nothing", {}, false},
        {"a folder that begins with the same name", {{files + " of before"}, {}, 0, 0}, false},
        {"a folder inside", {{files + "/private"}, {}, 0, 0}, true},
        {"this folder", {{files}, {}, 0, 0}, true},
        {"the folder where this one is", {{parent}, {}, 0, 0}, true},
        {"the other types", {{}, {".jpg"}, 0, 0}, true},
        {"the small files", {{}, {}, 1, 0}, true},
        {"the large files", {{}, {}, 0, 5000}, true},
    };

    for (const auto& [leftOut, filters, expected] : cases) {
        CAPTURE(leftOut);
        scene.preferences.setScanFilters(filters);
        REQUIRE(scene.scan.start(scene.request(scene.files)));
        CHECK(scene.end(scene.finished.count()).filtered == expected);
    }
}

TEST_CASE("the paths in the index begin with the folder of the summary, however it was written") {
    Scene scene;
    test_support::writeFile(scene.files / "one.bin", "mine");

    REQUIRE(scene.scan.start(scene.request(scene.files / ".." / "files" / "")));

    CHECK(scene.end().folder.toStdString() == scene.files.string());
    CHECK(scene.scan.lastResult().index().all().front().fullPath == (scene.files / "one.bin").string());
}

TEST_CASE("the index keeps the files of every folder that has been scanned") {
    Scene scene;
    test_support::writeFile(scene.files / "a" / "one.bin", "mine");
    test_support::writeFile(scene.files / "b" / "two.bin", "mine");

    REQUIRE(scene.scan.start(scene.request(scene.files / "a")));
    scene.end(0);
    REQUIRE(scene.scan.start(scene.request(scene.files / "b")));

    CHECK(scene.end(1).files == 1);
    CHECK(scene.index() == std::vector<std::string>{"files/a/one.bin", "files/b/two.bin"});
}

TEST_CASE("the progress arrives now and then, and not at each file") {
    Scene scene;
    for (int i = 0; i < 3000; ++i)
        test_support::writeFile(scene.files / std::to_string(i), "mine");
    const QSignalSpy progress(&scene.scan, &ScanService::progressed);

    REQUIRE(scene.scan.start(scene.request(scene.files)));

    CHECK(scene.end().files == 3000);
    CHECK(progress.count() < 300);
}

TEST_CASE("a change that arrives during a scan is written when the scan ends") {
    Scene scene;
    test_support::writeFile(scene.files / "deleted.bin", "mine");
    test_support::writeFile(scene.files / "kept.bin", "mine");
    FileEntry deleted;
    deleted.fullPath = (scene.files / "deleted.bin").string();
    FileEntry added;
    added.fullPath = (scene.files / "added.bin").string();
    added.sizeLogical = 7;
    const QSignalSpy changes(&scene.scan.lastResult(), &LastResult::changed);

    REQUIRE(scene.scan.start(scene.request(scene.files)));
    scene.scan.record({{ScanEventType::FileRemoved, deleted}, {ScanEventType::FileAdded, added}});

    REQUIRE(QTest::qWaitFor([&] { return changes.count() == 2; }, 60000));
    CHECK(scene.index() == std::vector<std::string>{"files/added.bin", "files/kept.bin"});
    CHECK(scene.end().files == 2);
}

TEST_CASE("the changes are written in the order they arrive") {
    Scene scene;
    FileEntry entry;
    std::vector<ScanEvent> changes;
    for (int i = 0; i < 1000; ++i) {
        entry.fullPath = (scene.files / std::to_string(i)).string();
        changes.emplace_back(ScanEventType::FileAdded, entry);
        changes.emplace_back(ScanEventType::FileRemoved, entry);
    }
    changes.pop_back();
    const QSignalSpy written(&scene.scan.lastResult(), &LastResult::changed);

    scene.scan.record(changes);
    entry.sizeLogical = 7;
    scene.scan.record({{ScanEventType::FileUpdated, entry}});

    REQUIRE(QTest::qWaitFor([&] { return written.count() == 2; }, 60000));
    const std::vector<FileEntry> left = scene.scan.lastResult().index().all();
    REQUIRE(left.size() == 1);
    CHECK(left.front().fullPath == entry.fullPath);
    CHECK(left.front().sizeLogical == 7);
}
