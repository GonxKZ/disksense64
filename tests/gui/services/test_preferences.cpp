#include <doctest/doctest.h>

#include <QDir>
#include <QSignalSpy>

#include "services/preferences.h"
#include "tests/support/test_support.h"

static QString settingsIn(const test_support::TemporaryFolder& folder) {
    return QString::fromStdString((folder.path() / "settings.conf").string());
}

TEST_CASE("without a file of settings, a scan takes in every file") {
    test_support::TemporaryFolder folder;
    const Preferences preferences(settingsIn(folder));

    const ScanFilters filters = preferences.scanFilters();
    CHECK(filters.excludedFolders.isEmpty());
    CHECK(filters.fileTypes.isEmpty());
    CHECK(filters.minFileSize == 0);
    CHECK(filters.maxFileSize == 0);
    CHECK(preferences.startFolder() == QDir::homePath());
    CHECK(preferences.showsWelcome());
}

TEST_CASE("what is chosen is there when the program starts again") {
    test_support::TemporaryFolder folder;
    {
        Preferences preferences(settingsIn(folder));
        preferences.setScanFilters({{"/data/cache"}, {".jpg", ".png"}, 1024, 4096});
        preferences.setStartFolder("/data");
        preferences.setLanguage("es");
        preferences.setShowsWelcome(false);
        preferences.setValue("automation/tasks", QStringList{"/data"});
    }

    const Preferences preferences(settingsIn(folder));
    const ScanFilters filters = preferences.scanFilters();
    CHECK(filters.excludedFolders == QStringList{"/data/cache"});
    CHECK(filters.fileTypes == QStringList{".jpg", ".png"});
    CHECK(filters.minFileSize == 1024);
    CHECK(filters.maxFileSize == 4096);
    CHECK(preferences.startFolder() == "/data");
    CHECK(preferences.language() == "es");
    CHECK_FALSE(preferences.showsWelcome());
    CHECK(preferences.value("automation/tasks").toStringList() == QStringList{"/data"});
}

TEST_CASE("a type of file can be written in several ways, and the scanner receives only one") {
    for (const char* text : {"jpg", ".jpg", "*.jpg", " JPG "}) {
        CAPTURE(text);
        CHECK(Preferences::fileType(text) == ".jpg");
    }
    CHECK(Preferences::fileType("7z") == ".7z");
    CHECK(Preferences::fileType("ñu") == ".ñu");
    for (const char* text : {"", " ", "*", ".", "*.*", "photo?.jpg", "tar.gz", "a/b", "jpg png"}) {
        CAPTURE(text);
        CHECK(Preferences::fileType(text).isEmpty());
    }
}

TEST_CASE("a file of settings that somebody has written by hand cannot leave a scan without files") {
    test_support::TemporaryFolder folder;
    {
        QSettings file(settingsIn(folder), QSettings::NativeFormat);
        file.setValue("scan/fileTypes", QStringList{"*", "", "*.TXT"});
        file.setValue("scan/excludedFolders", QStringList{"", "cache", "/data/../data/old/"});
        file.setValue("scan/minFileSize", "many");
        // The settings of before, which nobody read
        file.setValue("fileTypes", QStringList{"*.jpg"});
        file.setValue("exclusions", QStringList{"/"});
    }

    const ScanFilters filters = Preferences(settingsIn(folder)).scanFilters();
    CHECK(filters.fileTypes == QStringList{".txt"});
    CHECK(filters.excludedFolders == QStringList{"/data/old"});
    CHECK(filters.minFileSize == 0);
}

TEST_CASE("the window hears of a change once, and of nothing when all is the same") {
    test_support::TemporaryFolder folder;
    Preferences preferences(settingsIn(folder));
    const QSignalSpy changes(&preferences, &Preferences::changed);
    const ScanFilters filters = {{"/data/cache"}, {".jpg"}, 1024, 4096};

    preferences.setScanFilters(filters);
    CHECK(changes.count() == 1);
    preferences.setScanFilters(filters);
    CHECK(changes.count() == 1);
    preferences.setLanguage("es");
    CHECK(changes.count() == 2);
}
