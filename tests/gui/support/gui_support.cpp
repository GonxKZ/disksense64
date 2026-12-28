#include "tests/gui/support/gui_support.h"

#include <doctest/doctest.h>

#include <QApplication>
#include <QFileDialog>
#include <QLineEdit>
#include <QTest>
#include <QTimer>

namespace test_support {

template <typename T> static T* withText(MainWindow& window, const QString& text) {
    for (T* candidate : window.findChildren<T*>()) {
        if (candidate->text() == text)
            return candidate;
    }
    FAIL("nothing in the window says: " << text.toStdString());
    return nullptr;
}

QAction* menuEntry(MainWindow& window, const QString& text) { return withText<QAction>(window, text); }

QPushButton* button(MainWindow& window, const QString& text) { return withText<QPushButton>(window, text); }

void answerFileDialog(const std::filesystem::path& path) {
    auto* timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, [timer, text = QString::fromStdString(path.string())] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        timer->deleteLater();
        dialog->findChild<QLineEdit*>("fileNameEdit")->setText(text);
        QMetaObject::invokeMethod(dialog, "accept");
    });
    timer->start(20);
}

void scanFolder(MainWindow& window, const std::filesystem::path& folder) {
    window.onDashboardScanRequested(QString::fromStdString(folder.string()));
    waitForScan(window);
}

void waitForScan(MainWindow& window) {
    REQUIRE(window.isScanActive());
    REQUIRE(QTest::qWaitFor([&] { return !window.isScanActive(); }, 30000));
}

} // namespace test_support
