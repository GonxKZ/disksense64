#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "tests/gui/support/page_check.h"

using test_support::checkPage;

// A text of the dashboard, which is in Spanish too
static QString translated() { return QCoreApplication::translate("DashboardTab", "Quick Access"); }

namespace {

// A page without problems, for each test to break it in one place
struct Page {
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    QPushButton* button = new QPushButton(translated());
    QLineEdit* field = new QLineEdit("what a person has written");
    QPlainTextEdit* panel = new QPlainTextEdit("[12:34:56] " + translated());

    Page() {
        for (QWidget* widget : std::initializer_list<QWidget*>{button, field, panel})
            layout->addWidget(widget);
        field->setAccessibleName(translated());
        panel->setAccessibleName(translated());
        panel->setReadOnly(true);
        QObject::connect(button, &QPushButton::clicked, page, &QWidget::close);
        QObject::connect(field, &QLineEdit::textChanged, page, &QWidget::setWindowTitle);
    }
};

} // namespace

// Without the signal, disconnect() also takes away what the control needs to work, and Qt gives a warning
static void leaveWithoutUse(const QPushButton* button) {
    QObject::disconnect(button, &QPushButton::clicked, nullptr, nullptr);
}
static void leaveWithoutUse(const QLineEdit* field) {
    QObject::disconnect(field, &QLineEdit::textChanged, nullptr, nullptr);
}

static std::string problemsAfter(const std::function<void(Page&)>& breakIt) {
    return checkPage([&breakIt] {
               Page page;
               breakIt(page);
               return page.page;
           })
        .problems;
}

TEST_CASE("a page where all is well has no problems") {
    const auto report = checkPage([] { return Page().page; });

    CHECK(report.problems == "");
    CHECK(report.controls == 3);
}

TEST_CASE("each control needs a name") {
    CHECK(problemsAfter([](Page& page) { page.field->setAccessibleName({}); }) == "QLineEdit \"\" has no name\n");
    CHECK(problemsAfter([](Page& page) { page.panel->setAccessibleName({}); }) == "QPlainTextEdit \"\" has no name\n");

    // The label next to it is as good
    CHECK(problemsAfter([](Page& page) {
              page.field->setAccessibleName({});
              auto* label = new QLabel(translated());
              label->setBuddy(page.field);
              page.layout->addWidget(label);
          }) == "");
}

TEST_CASE("each control has to be within reach of the tabulator") {
    CHECK(problemsAfter([](Page& page) { page.button->setFocusPolicy(Qt::ClickFocus); }) ==
          doctest::Contains("cannot be reached with the tabulator"));

    // In a text that can be edited, the tabulator writes a tabulator
    CHECK(problemsAfter([](Page& page) { page.panel->setReadOnly(false); }) ==
          doctest::Contains("does not let the tabulator out"));
}

TEST_CASE("a table is one control, and so is a text with several links") {
    const QString links = R"(<a href="1">1</a> <a href="2">2</a>)";
    const auto create = [&links] {
        const Page page;
        auto* table = new QTableWidget(2, 1);
        table->setAccessibleName(translated());
        table->setHorizontalHeaderLabels({translated()});
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setTabKeyNavigation(false);
        auto* text = new QLabel(links);
        text->setTextInteractionFlags(Qt::TextBrowserInteraction);
        page.layout->addWidget(table);
        page.layout->addWidget(text);
        return page.page;
    };

    const auto report = checkPage(create, {.data = {links}});

    CHECK(report.problems == "");
    CHECK(report.controls == 5);
}

TEST_CASE("each control has to do something, or say why it does not") {
    CHECK(problemsAfter([](Page& page) { leaveWithoutUse(page.button); }) ==
          "QPushButton \"Quick Access\" does nothing\n");
    CHECK(problemsAfter([](Page& page) { leaveWithoutUse(page.field); }) ==
          "QLineEdit \"Quick Access\" does nothing\n");
    CHECK(problemsAfter([](Page& page) { page.button->setEnabled(false); }) ==
          doctest::Contains("is off and does not say why"));
    CHECK(problemsAfter([](Page& page) {
              page.button->setEnabled(false);
              page.button->setToolTip(translated());
          }) == "");
}

TEST_CASE("a field that is read when a button is pressed has to be declared") {
    const auto create = [] {
        const Page page;
        leaveWithoutUse(page.field);
        return page.page;
    };

    CHECK(checkPage(create).problems != "");
    CHECK(checkPage(create, {.readLater = {"Quick Access"}}).problems == "");
}

TEST_CASE("each text has to come from tr() and to be in Spanish") {
    CHECK(problemsAfter([](Page& page) { page.button->setText("Scan"); }) ==
          "QPushButton has a text that does not come from tr(): Scan\n");
    CHECK(problemsAfter([](Page& page) { page.field->setPlaceholderText(translated() + " again"); }) ==
          doctest::Contains("does not come from tr(): "));
    CHECK(problemsAfter([](Page& page) { page.button->setToolTip("Scan"); }) ==
          doctest::Contains("does not come from tr(): Scan"));
    CHECK(problemsAfter([](Page& page) {
              page.button->setText(QCoreApplication::translate("DashboardTab", "Nobody has translated this"));
          }) == "There is no Spanish for: Nobody has translated this\n");
}

TEST_CASE("so does each line of a panel of results") {
    const auto create = [] {
        const Page page;
        page.panel->appendPlainText("[12:34:56] what another program has said");
        return page.page;
    };

    CHECK(checkPage(create).problems ==
          "QPlainTextEdit has a text that does not come from tr(): what another program has said\n");
    CHECK(checkPage(create, {.data = {"what another program has said"}}).problems == "");
}

TEST_CASE("the name of a file has no translation, and it is declared") {
    const auto create = [] {
        const Page page;
        page.layout->addWidget(new QLabel("photo.jpg"));
        return page.page;
    };

    CHECK(checkPage(create).problems == "QLabel has a text that does not come from tr(): photo.jpg\n");
    CHECK(checkPage(create, {.data = {"photo.jpg"}}).problems == "");
}
