#include <doctest/doctest.h>

#include <algorithm>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSpinBox>

#include "tests/gui/support/page_check.h"

using test_support::Scene;

// The dialog as a person sees it, opened with the menu
struct Settings {
    explicit Settings(const Scene& scene) {
        test_support::menuEntry(scene.window, "Settings...")->trigger();
        dialog = test_support::openDialog(scene.window, "Settings");
    }

    void press(QDialogButtonBox::StandardButton which) const {
        dialog->findChild<QDialogButtonBox*>()->button(which)->click();
    }

    template <typename Field> Field& field(const char* label) const {
        return test_support::field<Field>(*dialog, label);
    }

    bool says(const QString& problem) const {
        const auto labels = dialog->findChildren<QLabel*>();
        return std::any_of(labels.begin(), labels.end(), [&problem](const QLabel* label) {
            return label->isVisible() && label->text().contains(problem);
        });
    }

    QDialog* dialog = nullptr;
};

TEST_CASE("with a folder, a type and a size in the settings, a scan only takes in the files that meet them") {
    Scene scene;
    test_support::writeFile(scene.files / "big.jpg", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "small.jpg", std::string(500, 'a'));
    test_support::writeFile(scene.files / "big.txt", std::string(3000, 'a'));
    test_support::writeFile(scene.files / "cache" / "big.jpg", std::string(3000, 'a'));

    const Settings settings(scene);
    test_support::answerFileDialog(scene.files / "cache");
    test_support::button(*settings.dialog, "Add...")->click();
    auto* excluded = settings.dialog->findChild<QListWidget*>();
    test_support::waitUntil([&] { return excluded->count() == 1; });
    settings.field<QLineEdit>("File types:").setText("*.JPG");
    settings.field<QSpinBox>("Minimum size:").setValue(1);
    settings.press(QDialogButtonBox::Ok);
    CHECK_FALSE(settings.dialog->isVisible());
    test_support::scanFolder(scene, scene.files);

    const std::vector<FileEntry> files = scene.services.lastResult.index().all();
    REQUIRE(files.size() == 1);
    CHECK(files.front().fullPath == (scene.files / "big.jpg").string());
}

TEST_CASE("the dialog shows what was chosen, and forgets it with Restore Defaults") {
    Scene scene;
    Preferences& preferences = scene.services.preferences;
    preferences.setScanFilters({{"/data/cache"}, {".jpg", ".png"}, 1024, 4096});
    preferences.setLanguage("es");

    const Settings settings(scene);
    CHECK(settings.field<QLineEdit>("File types:").text().toStdString() == ".jpg, .png");
    CHECK(settings.field<QSpinBox>("Minimum size:").value() == 1);
    CHECK(settings.field<QSpinBox>("Maximum size:").value() == 4);
    CHECK(settings.field<QComboBox>("Language:").currentData().toString().toStdString() == "es");
    auto* excluded = settings.dialog->findChild<QListWidget*>();
    REQUIRE(excluded->count() == 1);

    settings.press(QDialogButtonBox::RestoreDefaults);
    settings.press(QDialogButtonBox::Ok);

    CHECK(preferences.scanFilters().excludedFolders.isEmpty());
    CHECK(preferences.scanFilters().fileTypes.isEmpty());
    CHECK(preferences.scanFilters().minFileSize == 0);
    CHECK(preferences.scanFilters().maxFileSize == 0);
}

TEST_CASE("cancelling changes nothing") {
    const Scene scene;
    const Settings settings(scene);
    settings.field<QLineEdit>("File types:").setText(".jpg");

    settings.press(QDialogButtonBox::Cancel);

    CHECK_FALSE(settings.dialog->isVisible());
    CHECK(scene.services.preferences.scanFilters().fileTypes.isEmpty());
}

TEST_CASE("what makes no sense is not saved, and the dialog says what it is") {
    const Scene scene;
    const Settings settings(scene);

    settings.field<QLineEdit>("File types:").setText(".jpg, photo?.png");
    settings.press(QDialogButtonBox::Ok);
    CHECK(settings.dialog->isVisible());
    CHECK(settings.says("photo?.png is not a type of file"));

    settings.field<QLineEdit>("File types:").clear();
    settings.field<QSpinBox>("Minimum size:").setValue(20);
    settings.field<QSpinBox>("Maximum size:").setValue(10);
    settings.press(QDialogButtonBox::Ok);
    CHECK(settings.dialog->isVisible());
    CHECK(settings.says("The maximum size is smaller than the minimum one"));

    CHECK(scene.services.preferences.scanFilters().fileTypes.isEmpty());
    CHECK(scene.services.preferences.scanFilters().minFileSize == 0);
}

TEST_CASE("however long what makes no sense is, the dialog does not get wider") {
    const Scene scene;
    const Settings settings(scene);
    const int before = settings.dialog->minimumSizeHint().width();

    settings.field<QLineEdit>("File types:").setText(QString(500, 'a') + "?");
    settings.press(QDialogButtonBox::Ok);

    CHECK(settings.says("a? is not a type of file"));
    CHECK(settings.dialog->minimumSizeHint().width() == before);
}

TEST_CASE("if the settings cannot be saved, the dialog says it and stays open, and cancelling it changes nothing") {
    const Scene scene;
    const auto file = scene.folder.path() / "settings.conf";
    // Where there is a folder, not even root can write a file
    std::filesystem::create_directories(file);
    const Settings settings(scene);

    settings.field<QLineEdit>("File types:").setText(".jpg");
    settings.press(QDialogButtonBox::Ok);

    CHECK(settings.dialog->isVisible());
    CHECK(settings.says("The settings could not be saved in " + test_support::toQString(file)));
    settings.press(QDialogButtonBox::Cancel);
    CHECK(scene.services.preferences.scanFilters().fileTypes.isEmpty());
}

TEST_CASE("a folder can be taken out of the list, and none can be there twice") {
    const Scene scene;
    std::filesystem::create_directories(scene.files);
    const Settings settings(scene);
    auto* excluded = settings.dialog->findChild<QListWidget*>();
    for (int i = 0; i < 2; ++i) {
        test_support::answerFileDialog(scene.files);
        test_support::button(*settings.dialog, "Add...")->click();
        test_support::waitUntil([&] { return settings.dialog->findChild<QDialog*>() == nullptr; });
    }
    REQUIRE(excluded->count() == 1);

    excluded->setCurrentRow(0);
    test_support::button(*settings.dialog, "Remove")->click();
    test_support::button(*settings.dialog, "Remove")->click();

    CHECK(excluded->count() == 0);
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto useIt = [](Scene&, QWidget& dialog) {
        test_support::field<QSpinBox>(dialog, "Minimum size:").setValue(20);
        test_support::field<QSpinBox>(dialog, "Maximum size:").setValue(10);
        dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    };
    const auto report = test_support::checkDialog(
        "settings", useIt,
        {.data = {"Español", "English"},
         .readLater = {"Language:", "Excluded directories", "File types:", "Minimum size:", "Maximum size:"}});

    CHECK(report.problems == "");
    CHECK(report.controls == 12);
}
