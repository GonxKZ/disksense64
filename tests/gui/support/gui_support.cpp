#include "tests/gui/support/gui_support.h"

#include <doctest/doctest.h>

#include <QApplication>
#include <QFileDialog>
#include <QLineEdit>
#include <QTest>
#include <QTimer>

#include "ui/mainwindow.h"

namespace test_support {

void scanFolder(MainWindow& window, const std::filesystem::path& folder) {
    window.onDashboardScanRequested(QString::fromStdString(folder.string()));
    REQUIRE(window.isScanActive());
    REQUIRE(QTest::qWaitFor([&] { return !window.isScanActive(); }, 30000));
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

} // namespace test_support
