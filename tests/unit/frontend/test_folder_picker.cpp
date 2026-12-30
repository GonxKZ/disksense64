#include <QFileDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QTest>

#include "modules/frontend/widgets/folder_picker.h"

class FolderPickerTest : public QObject {
    Q_OBJECT

private slots:
    void aFolderThatIsWrittenIsUsedWithoutAsking();
    void withoutAFolderItAsksForOneAndWritesItDown();
    void givingUpUsesNothing();
};

void FolderPickerTest::aFolderThatIsWrittenIsUsedWithoutAsking() {
    FolderPicker picker("/");
    const QSignalSpy changes(&picker, &FolderPicker::folderChanged);
    QStringList used;

    picker.findChild<QLineEdit*>()->setText("  /data/my photos ");
    picker.withFolder([&](const QString& folder) { used << folder; });

    QCOMPARE(used, QStringList{"/data/my photos"});
    QCOMPARE(picker.folder(), "/data/my photos");
    QCOMPARE(changes.last().first().toString(), "/data/my photos");
    QVERIFY(!picker.findChild<QFileDialog*>());
}

void FolderPickerTest::withoutAFolderItAsksForOneAndWritesItDown() {
    const QTemporaryDir start;
    FolderPicker picker(start.path());
    QStringList used;

    picker.withFolder([&](const QString& folder) { used << folder; });
    auto* dialog = picker.findChild<QFileDialog*>();
    QVERIFY(dialog);
    QCOMPARE(dialog->directory().absolutePath(), start.path());
    QVERIFY(used.isEmpty());
    QMetaObject::invokeMethod(dialog, "accept");

    QCOMPARE(used, QStringList{start.path()});
    QCOMPARE(picker.folder(), start.path());
}

void FolderPickerTest::givingUpUsesNothing() {
    FolderPicker picker("/");
    picker.findChild<QPushButton*>()->click();
    QVERIFY(picker.findChild<QFileDialog*>());

    picker.findChild<QFileDialog*>()->reject();

    QVERIFY(picker.folder().isEmpty());
}

QTEST_MAIN(FolderPickerTest)
#include "test_folder_picker.moc"
