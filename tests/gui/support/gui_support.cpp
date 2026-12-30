#include "tests/gui/support/gui_support.h"

#include <doctest/doctest.h>

#include <unistd.h>

#include <QApplication>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QTest>
#include <QTimer>

#include "modules/frontend/widgets/folder_picker.h"
#include "modules/frontend/widgets/progress_row.h"

namespace fs = std::filesystem;

namespace test_support {

QString toQString(const fs::path& path) { return QString::fromStdString(path.string()); }

QWidget& Scene::tab(const char* name) const {
    auto* tab = window.findChild<QTabWidget*>()->findChild<QWidget*>(name);
    REQUIRE(tab);
    return *tab;
}

QString plain(QString text) {
    for (const QChar mark : {openingMark, closingMark, QChar(u'&')})
        text.remove(mark);
    return text;
}

template <typename T> static T* withText(const QWidget& parent, const QString& text) {
    for (T* candidate : parent.findChildren<T*>()) {
        if (plain(candidate->text()) == text)
            return candidate;
    }
    FAIL("nothing here says: " << text.toStdString());
    return nullptr;
}

QAction* menuEntry(const QWidget& parent, const QString& text) { return withText<QAction>(parent, text); }

QPushButton* button(const QWidget& parent, const QString& text) { return withText<QPushButton>(parent, text); }

QCheckBox* checkBox(const QWidget& parent, const QString& text) { return withText<QCheckBox>(parent, text); }

QWidget& withLabel(const QWidget& parent, const QString& text) {
    QWidget* field = withText<QLabel>(parent, text)->buddy();
    REQUIRE(field);
    return *field;
}

QDialog* openDialog(const MainWindow& window, const QString& title) {
    for (QDialog* dialog : window.findChildren<QDialog*>()) {
        if (dialog->isVisible() && dialog->windowTitle() == title)
            return dialog;
    }
    FAIL("this dialog is not open: " << title.toStdString());
    return nullptr;
}

std::string hint(const QAction& entry) {
    for (const QObject* place : entry.associatedObjects()) {
        const auto* menu = qobject_cast<const QMenu*>(place);
        if (menu && menu->toolTipsVisible())
            return entry.toolTip().toStdString();
    }
    return "";
}

std::string results(const QWidget& parent) { return parent.findChild<QPlainTextEdit*>()->toPlainText().toStdString(); }

std::string progress(const QWidget& parent) {
    return parent.findChild<ProgressRow*>()->findChild<QLabel*>()->text().toStdString();
}

void writeFolder(const QWidget& parent, const fs::path& folder) {
    parent.findChild<FolderPicker*>()->setFolder(toQString(folder));
}

void answerFileDialog(const fs::path& path) {
    auto* timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, [timer, text = toQString(path)] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        timer->deleteLater();
        dialog->findChild<QLineEdit*>("fileNameEdit")->setText(text);
        // accept() does not return until the question about replacing the file has its answer
        QTimer::singleShot(0, dialog, [dialog] {
            if (const auto* question = dialog->findChild<QMessageBox*>())
                question->button(QMessageBox::Yes)->click();
        });
        QMetaObject::invokeMethod(dialog, "accept");
    });
    timer->start(20);
}

void waitUntil(const std::function<bool()>& condition) { REQUIRE(QTest::qWaitFor(condition, 60000)); }

void waitForProgress(const QWidget& parent, const std::string& text) {
    waitUntil([&] { return progress(parent).find(text) != std::string::npos; });
}

void scanFolder(Scene& scene, const fs::path& folder) {
    scene.window.scan(toQString(folder));
    REQUIRE(scene.services.scan.state() == ScanService::State::Scanning);
    waitUntil([&] { return scene.services.scan.state() == ScanService::State::Idle; });
}

void checkUnreadableFolders(const char* name, const QString& starter) {
    const Scene scene;
    const QWidget& tab = scene.tab(name);
    QPushButton* start = button(tab, starter);
    const auto check = [&](const fs::path& folder, const std::string& reason) {
        CAPTURE(folder);
        writeFolder(tab, folder);
        start->click();
        waitUntil([start] { return start->isEnabled(); });
        CHECK(progress(tab) == "It has failed: " + reason);
    };

    check(scene.folder.path() / "missing", "No such file or directory");
    writeFile(scene.folder.path() / "file", "mine");
    check(scene.folder.path() / "file", "Not a directory");
    // Nobody keeps root out of a folder
    if (geteuid() == 0)
        return;
    const fs::path closed = scene.folder.path() / "closed";
    fs::create_directories(closed);
    fs::permissions(closed, fs::perms::none);
    check(closed, "Permission denied");
    fs::permissions(closed, fs::perms::owner_all);
}

void createSlowFolder(const fs::path& folder) {
    for (int i = 0; i < 20000; ++i)
        writeFile(folder / std::to_string(i / 100) / std::to_string(i), "slow");
}

void replaceProgram(const std::string& name, const std::string& script) {
    static const TemporaryFolder programs;
    const fs::path file = programs.path() / name;
    writeFile(file, "#!/bin/sh\n" + script);
    fs::permissions(file, fs::perms::owner_all);
    setVariable("PATH", programs.path().string() + ":/usr/bin:/bin");
}

} // namespace test_support
