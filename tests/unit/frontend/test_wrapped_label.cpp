#include <QVBoxLayout>
#include <QtTest/QTest>

#include "modules/frontend/widgets/wrapped_label.h"

class WrappedLabelTest : public QObject {
    Q_OBJECT

private slots:
    void aLongTextTakesMoreLines();
    void aNameIsReadAsItIsAndDoesNotWidenTheWindow();
};

void WrappedLabelTest::aLongTextTakesMoreLines() {
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    layout->addWidget(createWrappedLabel(QString("word ").repeated(100)));

    QVERIFY(window.heightForWidth(200) > window.heightForWidth(2000));
}

void WrappedLabelTest::aNameIsReadAsItIsAndDoesNotWidenTheWindow() {
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* label = createWrappedLabel("a");
    layout->addWidget(label);
    const int before = window.minimumSizeHint().width();

    label->setText("<b>a</b>" + QString(5000, 'a'));

    QCOMPARE(label->textFormat(), Qt::PlainText);
    QCOMPARE(window.minimumSizeHint().width(), before);
}

QTEST_MAIN(WrappedLabelTest)
#include "test_wrapped_label.moc"
