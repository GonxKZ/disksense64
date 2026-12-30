// Somebody who presses whatever there is, in any order and without waiting. When all has ended, every button that was
// on at the beginning has to be on again, and no line of progress can go on moving.
//
// Only for a review: MONKEY_FIRST and MONKEY_COUNT say which seeds to use.
#include <doctest/doctest.h>

#include <cstdlib>
#include <iostream>
#include <map>
#include <random>

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QTest>

#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/progress_row.h"
#include "tests/gui/support/gui_support.h"

namespace fs = std::filesystem;
using test_support::Scene;
using State = ScanService::State;

namespace {

int numberFrom(const char* variable, int otherwise) {
    const char* text = std::getenv(variable);
    return text ? std::atoi(text) : otherwise;
}

class Person {
public:
    Person(Scene& scene, unsigned seed)
        : m_scene(scene)
        , m_random(seed) {
        const fs::path root = scene.folder.path();
        m_folders = {scene.files,
                     scene.files / "sub",
                     scene.files / ".." / "files",
                     root / "big",
                     root / "big",
                     root / "missing",
                     root / "closed",
                     root / "a file",
                     root / "ends in a space ",
                     root / "<h1>odd\nname",
                     "",
                     "relative"};
    }

    void act() {
        switch (pick(16)) {
        case 0:
            tabs().setCurrentIndex(pick(tabs().count()));
            break;
        case 1:
        case 2:
        case 3:
            press();
            break;
        case 4:
            writeAFolder();
            break;
        case 5:
            chooseInTheMenu();
            break;
        case 6:
            m_scene.services.scan.start({test_support::toQString(folder()), pick(2) ? "automation" : ""});
            break;
        case 7:
            m_scene.services.scan.cancel();
            break;
        case 8:
            changeTheFiles();
            break;
        case 9:
            m_scene.window.scan(test_support::toQString(folder()));
            break;
        case 10:
            changeTheSettings();
            break;
        case 11:
            useAField();
            break;
        case 12:
            m_settingsCanBeSaved = !m_settingsCanBeSaved;
            fs::remove_all(m_scene.folder.path() / "settings.conf");
            if (!m_settingsCanBeSaved)
                fs::create_directories(m_scene.folder.path() / "settings.conf");
            break;
        default:
            QTest::qWait(pick(40));
        }
        QCoreApplication::processEvents();
    }

    int pick(int count) { return count > 0 ? std::uniform_int_distribution<int>(0, count - 1)(m_random) : 0; }
    fs::path folder() { return m_folders[static_cast<size_t>(pick(static_cast<int>(m_folders.size())))]; }

    void closeDialogs() {
        for (int i = 0; i < 20 && QApplication::activeModalWidget(); ++i) {
            QApplication::activeModalWidget()->close();
            QCoreApplication::processEvents();
        }
    }

private:
    QTabWidget& tabs() const { return *m_scene.window.findChild<QTabWidget*>(); }

    QWidget& page() const {
        QWidget* dialog = QApplication::activeModalWidget();
        return dialog ? *dialog : *tabs().currentWidget();
    }

    template <typename Control> Control* any() {
        QList<Control*> controls;
        for (Control* control : page().findChildren<Control*>()) {
            if (control->isVisible() && control->isEnabled())
                controls << control;
        }
        return controls.isEmpty() ? nullptr : controls[pick(static_cast<int>(controls.size()))];
    }

    void press() {
        if (auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget())) {
            answer(*dialog);
        } else if (auto* button = any<QAbstractButton>()) {
            button->click();
        }
    }

    void answer(QFileDialog& dialog) {
        if (pick(3) == 0) {
            dialog.reject();
            return;
        }
        const bool saves = dialog.acceptMode() == QFileDialog::AcceptSave;
        const fs::path answer = !saves      ? m_scene.files
                                : pick(4)   ? m_scene.folder.path() / ("list" + std::to_string(++m_lists) + ".csv")
                                            : fs::path("/proc/nobody/can/write.json");
        dialog.findChild<QLineEdit*>("fileNameEdit")->setText(test_support::toQString(answer));
        const QPointer<QFileDialog> open = &dialog;
        QMetaObject::invokeMethod(&dialog, "accept", Qt::QueuedConnection);
        QCoreApplication::processEvents();
        if (open && open->isVisible())
            open->reject();
    }

    void writeAFolder() {
        if (auto* picker = any<FolderPicker>())
            picker->setFolder(test_support::toQString(folder()));
    }

    void chooseInTheMenu() {
        if (QApplication::activeModalWidget())
            return;
        QList<QAction*> entries;
        for (const QAction* menu : m_scene.window.menuBar()->actions()) {
            for (QAction* entry : menu->menu()->actions()) {
                if (entry->isEnabled() && !entry->isSeparator() && !entry->text().contains("xit"))
                    entries << entry;
            }
        }
        entries[pick(static_cast<int>(entries.size()))]->trigger();
    }

    void changeTheFiles() {
        const fs::path file = m_scene.files / ("new " + std::to_string(pick(20)));
        std::error_code ignored;
        if (!fs::remove(file, ignored))
            test_support::writeFile(file, "mine");
    }

    void changeTheSettings() {
        Preferences& preferences = m_scene.services.preferences;
        ScanFilters filters;
        if (pick(2))
            filters.excludedFolders << test_support::toQString(m_scene.files / "sub");
        if (pick(2))
            filters.fileTypes << ".jpg";
        filters.minFileSize = pick(2) ? 1024 : 0;
        preferences.setScanFilters(filters);
        preferences.setLanguage(pick(2) ? "es" : "en");
        preferences.setShowsWelcome(pick(2));
    }

    void useAField() {
        if (auto* field = any<QLineEdit>(); field && pick(2))
            field->setText(QStringList{"jpg", "", ".tmp, .log", "a?b", " "}[pick(5)]);
        if (auto* choices = any<QComboBox>())
            choices->setCurrentIndex(pick(choices->count()));
        if (auto* number = any<QSpinBox>())
            number->setValue(pick(30));
        if (auto* list = any<QListWidget>())
            list->setCurrentRow(pick(list->count()));
    }

    Scene& m_scene;
    std::mt19937 m_random;
    std::vector<fs::path> m_folders;
    bool m_settingsCanBeSaved = true;
    int m_lists = 0;
};

} // namespace

static void prepare(const Scene& scene) {
    const fs::path root = scene.folder.path();
    for (int i = 0; i < 40; ++i)
        test_support::writeFile(scene.files / (i % 2 ? "sub" : ".") / (std::to_string(i) + (i % 3 ? ".jpg" : ".tmp")),
                                std::string(static_cast<size_t>(i) * 100, 'a'));
    for (int i = 0; i < 4000; ++i)
        test_support::writeFile(root / "big" / std::to_string(i / 100) / std::to_string(i), "mine");
    test_support::writeFile(root / "a file", "mine");
    test_support::writeFile(scene.files / "not utf-8 \xff\xfe.tmp", "mine");
    test_support::writeFile(scene.files / "%1 %2 %n &a.log", "mine");
    test_support::writeFile(scene.files / "turned \u202Egpj.tmp", "mine");
    test_support::writeFile(root / "ends in a space " / "one.log", "mine");
    test_support::writeFile(root / "<h1>odd\nname" / "<b>\n.tmp", "mine");
    fs::create_directories(root / "closed");
    fs::permissions(root / "closed", fs::perms::none);
}

// The folder that nobody can open has to be open again before it can be removed
struct Reopen {
    fs::path folder;
    ~Reopen() {
        std::error_code ignored;
        fs::permissions(folder, fs::perms::owner_all, ignored);
    }
};

static std::map<ScanSummary::Outcome, int> outcomes;

static void actAtRandom(unsigned seed) {
    CAPTURE(seed);
    Scene scene;
    prepare(scene);
    const Reopen reopen{scene.folder.path() / "closed"};
    Person person(scene, seed);
    scene.window.show();

    // Somebody who asks for another scan, or cancels, as soon as something is heard, as a scheduled scan could
    int left = 6;
    const auto answerAtOnce = [&] {
        if (left > 0 && person.pick(3) == 0) {
            --left;
            if (person.pick(3) == 0)
                scene.services.scan.cancel();
            else
                scene.services.scan.start({test_support::toQString(person.folder()), person.pick(2) ? "automation" : ""});
        }
    };
    int started = 0;
    int finished = 0;
    const QObject listener; // It goes away before the scene, and what is below stops hearing
    QObject::connect(&scene.services.scan, &ScanService::finished, &listener, answerAtOnce);
    QObject::connect(&scene.services.scan, &ScanService::stateChanged, &listener, answerAtOnce);
    QObject::connect(&scene.services.lastResult, &LastResult::changed, &listener, answerAtOnce);
    QObject::connect(&scene.services.scan, &ScanService::started, &listener, [&] {
        ++started;
        CHECK(started == finished + 1);
    });
    QObject::connect(&scene.services.scan, &ScanService::finished, &listener, [&](const ScanSummary& summary) {
        ++outcomes[summary.outcome];
        ++finished;
        CHECK(started == finished);
    });

    const int actions = 40 + person.pick(60);
    for (int i = 0; i < actions; ++i)
        person.act();
    if (person.pick(2)) // It closes in the middle of whatever there is
        return;

    left = 0;
    person.closeDialogs();
    test_support::waitUntil([&] {
        return scene.services.scan.state() == State::Idle && scene.services.tasks.children().isEmpty();
    });
    person.closeDialogs();
    CHECK(started == finished);
    CHECK_FALSE(test_support::menuEntry(scene.window, "Cancel Scan")->isEnabled());
    for (const auto& [name, starters] : std::map<const char*, QStringList>{
             {"duplicates", {"Start Scan", "Find Duplicates"}},
             {"visualization", {"Generate Visualization"}},
             {"residue", {"Analyze"}},
             {"top_files", {"Analyze Top Files"}},
             {"health", {"Scan Disks (SMART)"}},
             {"remote", {"Scan Remote (SSH)"}}}) {
        CAPTURE(name);
        const QWidget& tab = scene.tab(name);
        CHECK_FALSE(tab.findChild<ProgressRow*>()->isActive());
        CHECK(test_support::progress(tab).find("Cancelling") == std::string::npos);
        for (const QString& starter : starters)
            CHECK(test_support::button(tab, starter)->isEnabled());
    }
}

// The file dialog of Qt complains when it cannot watch a folder that is closed
static QtMessageHandler before = nullptr;
static void hear(QtMsgType type, const QMessageLogContext& context, const QString& text) {
    if (!text.startsWith("inotify_add_watch("))
        before(type, context, text);
}

TEST_CASE("whatever somebody presses, the window goes on working") {
    before = qInstallMessageHandler(hear);
    test_support::replaceProgram("smartctl", "sleep 0.05\n[ \"$1\" = --scan ] && echo '/dev/sda -d sat # x'\nexit 0");
    test_support::replaceProgram("ssh", "sleep 0.05\necho 7\nexit 255");
    const int first = numberFrom("MONKEY_FIRST", 1);
    const int count = numberFrom("MONKEY_COUNT", 3);
    for (int seed = first; seed < first + count; ++seed) {
        std::cout << "seed " << seed << std::endl;
        actAtRandom(static_cast<unsigned>(seed));
    }
    std::cout << "scans: " << outcomes[ScanSummary::Outcome::Finished] << " finished, "
              << outcomes[ScanSummary::Outcome::Cancelled] << " cancelled, " << outcomes[ScanSummary::Outcome::Failed]
              << " failed" << std::endl;
}
