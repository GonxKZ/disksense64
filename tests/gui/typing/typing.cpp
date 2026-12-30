// Writes a path in the field of a folder, one key at a time, and says how long the window takes with each one.
// Only for a review: typing <path>
#include <algorithm>
#include <iostream>

#include <QApplication>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QTest>

#include "modules/frontend/widgets/folder_picker.h"

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    FolderPicker picker("/");
    picker.show();
    auto* field = picker.findChild<QLineEdit*>();
    qint64 longest = 0;
    for (const QChar key : QString::fromLocal8Bit(argv[1])) {
        QElapsedTimer time;
        time.start();
        QTest::keyClicks(field, QString(key));
        if (time.elapsed() > 50) {
            std::cout << "the key \"" << QString(key).toStdString() << "\" after \""
                      << field->text().chopped(1).toStdString() << "\" took " << time.elapsed() << " ms" << std::endl;
        }
        longest = std::max(longest, time.elapsed());
    }
    std::cout << "written: \"" << field->text().toStdString() << "\", the slowest key took " << longest << " ms"
              << std::endl;
}
