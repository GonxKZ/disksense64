#include <QtTest/QTest>

#include "modules/frontend/text.h"

using modules::frontend::printable;
using modules::frontend::sizeText;

class TextTest : public QObject {
    Q_OBJECT

private slots:
    void aNameStaysOnOneLineAndInItsOrder_data();
    void aNameStaysOnOneLineAndInItsOrder();
    void aSizeIsWrittenWithItsUnit();
};

void TextTest::aNameStaysOnOneLineAndInItsOrder_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("expected");

    QTest::newRow("usual") << QString("año 2023 <b>&amp; 日本.jpg") << QString("año 2023 <b>&amp; 日本.jpg");
    QTest::newRow("line break") << QString("a\nb\r\tc") << QString("a?b??c");
    QTest::newRow("order to the screen") << QString(u"a\u001B[2Jb\u009Bc") << QString("a?[2Jb?c");
    QTest::newRow("line and paragraph") << QString(u"a\u2028b\u2029c") << QString("a?b?c");
    // Shown as "photoexe.jpg", and it is a program
    QTest::newRow("turned around") << QString(u"photo\u202Egpj.exe") << QString("photo?gpj.exe");
    QTest::newRow("isolated") << QString(u"a\u2066b\u2069c") << QString("a?b?c");
    QTest::newRow("emoji") << QString(u"\U0001F4F7.jpg") << QString(u"\U0001F4F7.jpg");
}

void TextTest::aNameStaysOnOneLineAndInItsOrder() {
    QFETCH(const QString, name);

    QTEST(printable(name), "expected");
    QTEST(printable(name.toStdString()), "expected");
}

void TextTest::aSizeIsWrittenWithItsUnit() {
    QCOMPARE(sizeText(0), "0 bytes");
    QCOMPARE(sizeText(1023), "1023 bytes");
    QCOMPARE(sizeText(1024), "1.0 kB");
    QCOMPARE(sizeText(3 << 20), "3.0 MB");
    QCOMPARE(sizeText(1536ULL << 30), "1.5 TB");
}

QTEST_MAIN(TextTest)
#include "test_text.moc"
