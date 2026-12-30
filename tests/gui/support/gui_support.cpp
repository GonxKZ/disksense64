#include "tests/gui/support/gui_support.h"

#include <doctest/doctest.h>

#include <QApplication>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTest>
#include <QTimer>

#include "modules/frontend/widgets/progress_row.h"

namespace test_support {

template <typename T> static T* withText(const QWidget& parent, const QString& text) {
    for (T* candidate : parent.findChildren<T*>()) {
        if (candidate->text() == text)
            return candidate;
    }
    FAIL("nothing here says: " << text.toStdString());
    return nullptr;
}

QAction* menuEntry(MainWindow& window, const QString& text) { return withText<QAction>(window, text); }

QPushButton* button(const QWidget& parent, const QString& text) { return withText<QPushButton>(parent, text); }

std::string hint(const QAction& entry) {
    for (const QObject* place : entry.associatedObjects()) {
        const auto* menu = qobject_cast<const QMenu*>(place);
        if (menu && menu->toolTipsVisible())
            return entry.toolTip().toStdString();
    }
    return "";
}

std::string results(MainWindow& window) {
    QString text;
    for (const auto* panel : window.findChildren<ResultsDisplay*>())
        text += panel->findChild<QPlainTextEdit*>()->toPlainText();
    return text.toStdString();
}

std::string progress(const QWidget& parent) {
    return parent.findChild<ProgressRow*>()->findChild<QLabel*>()->text().toStdString();
}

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

void waitUntil(const std::function<bool()>& condition) { REQUIRE(QTest::qWaitFor(condition, 60000)); }

void scanFolder(MainWindow& window, const std::filesystem::path& folder) {
    window.onDashboardScanRequested(QString::fromStdString(folder.string()));
    waitForScan(window);
}

void waitForScan(MainWindow& window) {
    REQUIRE(window.isScanActive());
    REQUIRE(QTest::qWaitFor([&] { return !window.isScanActive(); }, 30000));
}

} // namespace test_support
