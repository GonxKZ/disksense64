#include "tests/gui/support/page_check.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <mutex>
#include <set>
#include <utility>

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMetaMethod>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTest>
#include <QTextEdit>
#include <QTranslator>

#include "window/registry.h"

namespace test_support {

namespace {

// Puts every text that goes through tr() between two marks, and remembers which ones have done it
class MarkingTranslator : public QTranslator {
public:
    using Text = std::pair<QByteArray, QByteArray>; // Its context and what it says in English

    MarkingTranslator() { REQUIRE(QCoreApplication::installTranslator(this)); }

    bool isEmpty() const override { return false; }

    QString translate(const char* context, const char* source, const char*, int) const override {
        // Those of Qt, such as the "Cancel" of its dialogs, come translated in its own catalogues
        const QByteArray name = context;
        if (!(name.size() > 1 && name[0] == 'Q' && name[1] >= 'A' && name[1] <= 'Z')) {
            // The background tasks use tr() too
            const std::lock_guard lock(m_mutex);
            m_texts.insert({name, source});
        }
        return openingMark + QString::fromUtf8(source) + closingMark;
    }

    std::set<Text> texts() const {
        const std::lock_guard lock(m_mutex);
        return m_texts;
    }

private:
    mutable std::mutex m_mutex;
    mutable std::set<Text> m_texts;
};

// While it lasts, the dates and the numbers are written as in this language
class LocaleChange {
public:
    explicit LocaleChange(const QLocale& locale) { QLocale::setDefault(locale); }
    ~LocaleChange() { QLocale::setDefault(m_before); }
    LocaleChange(const LocaleChange&) = delete;
    LocaleChange& operator=(const LocaleChange&) = delete;

private:
    const QLocale m_before;
};

// isSignalConnected() is only for the object itself. This gives it a public name
struct SignalAccess : QObject {
    using QObject::isSignalConnected;
};

class PageCheck {
public:
    PageCheck(QWidget& page, const PageFacts& facts)
        : m_page(page)
        , m_facts(facts) {}

    PageReport run() {
        m_page.show();
        REQUIRE(QTest::qWaitForWindowActive(&m_page, 30000));
        checkText(m_page, m_page.windowTitle());
        checkTexts(m_page);
        const std::set<const QWidget*> reached = reachWithTheTabulator();
        for (const QWidget* widget : m_page.findChildren<QWidget*>()) {
            if (!widget->isVisible())
                continue;
            checkTexts(*widget);
            if (isControl(*widget)) {
                ++m_report.controls;
                checkControl(*widget, reached.contains(widget));
            }
        }
        return m_report;
    }

private:
    void add(const QString& problem) { m_report.problems += problem.toStdString() + "\n"; }

    static bool isControl(const QWidget& widget) {
        // Parts of other controls, that nobody sees as something apart
        const QWidget* parent = widget.parentWidget();
        if (widget.focusProxy() || qobject_cast<const QScrollBar*>(&widget) ||
            qobject_cast<const QHeaderView*>(&widget) || qobject_cast<const QAbstractSpinBox*>(parent) ||
            qobject_cast<const QAbstractItemView*>(parent))
            return false;
        // A button that the tabulator skips is still a control
        return (widget.focusPolicy() & Qt::TabFocus) || qobject_cast<const QAbstractButton*>(&widget) ||
               qobject_cast<const QLineEdit*>(&widget) || qobject_cast<const QAbstractSpinBox*>(&widget) ||
               qobject_cast<const QComboBox*>(&widget) || qobject_cast<const QAbstractItemView*>(&widget) ||
               qobject_cast<const QPlainTextEdit*>(&widget) || qobject_cast<const QTextEdit*>(&widget);
    }

    static QString nameOf(const QWidget& control) {
        if (!control.accessibleName().isEmpty())
            return control.accessibleName();
        for (const QLabel* label : control.window()->findChildren<QLabel*>()) {
            if (label->buddy() == &control)
                return label->text();
        }
        if (qobject_cast<const QAbstractButton*>(&control) || qobject_cast<const QLabel*>(&control))
            return control.property("text").toString();
        return {};
    }

    static QString describe(const QWidget& control) {
        return QString("%1 \"%2\"").arg(control.metaObject()->className(), plain(nameOf(control)));
    }

    static bool onlyShows(const QWidget& control) {
        if (qobject_cast<const QLabel*>(&control))
            return true;
        if (const auto* view = qobject_cast<const QAbstractItemView*>(&control))
            return view->editTriggers() == QAbstractItemView::NoEditTriggers;
        return control.property("readOnly").toBool();
    }

    static bool isConnected(const QWidget& control) {
        const QMetaObject* type = control.metaObject();
        // The signals of QWidget are not about what the person does with this control
        for (int i = QWidget::staticMetaObject.methodCount(); i < type->methodCount(); ++i) {
            const QMetaMethod method = type->method(i);
            if (method.methodType() == QMetaMethod::Signal && (control.*&SignalAccess::isSignalConnected)(method))
                return true;
        }
        return false;
    }

    // In a text with links, the tabulator goes through all of them before it leaves
    static void goToTheNextControl() {
        const QWidget* control = QApplication::focusWidget();
        for (int links = 0; links < 10 && QApplication::focusWidget() == control; ++links)
            QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
    }

    std::set<const QWidget*> reachWithTheTabulator() {
        if (!m_page.focusWidget())
            QTest::keyClick(&m_page, Qt::Key_Tab);
        const QWidget* first = QApplication::focusWidget();
        std::set<const QWidget*> reached;
        while (QApplication::focusWidget() && reached.insert(QApplication::focusWidget()).second)
            goToTheNextControl();
        // After the last control it goes back to the first one. In any other place, one has kept it
        if (QApplication::focusWidget() != first)
            add(describe(*QApplication::focusWidget()) + " does not let the tabulator out");
        return reached;
    }

    void checkControl(const QWidget& control, bool reached) {
        const QString name = plain(nameOf(control));
        const QString what = describe(control);
        if (name.isEmpty())
            add(what + " has no name");
        if (!control.isEnabled()) {
            if (control.toolTip().isEmpty())
                add(what + " is off and does not say why");
            return;
        }
        if (!reached)
            add(what + " cannot be reached with the tabulator");
        if (!onlyShows(control) && !isConnected(control) && !m_facts.readLater.contains(name))
            add(what + " does nothing");
    }

    void checkTexts(const QWidget& widget) {
        checkText(widget, widget.toolTip());
        checkText(widget, widget.accessibleName());
        // Not in a loop over all the properties, because some have the name of a font or of an icon
        for (const char* property : {"text", "title", "placeholderText", "prefix", "suffix", "specialValueText"}) {
            // What is in a field has been written by a person
            if (qobject_cast<const QLineEdit*>(&widget) && property == QByteArray("text"))
                continue;
            checkText(widget, widget.property(property).toString());
        }
        if (const auto* tabs = qobject_cast<const QTabWidget*>(&widget)) {
            for (int i = 0; i < tabs->count(); ++i)
                checkText(widget, tabs->tabText(i));
        }
        if (const auto* choices = qobject_cast<const QComboBox*>(&widget)) {
            for (int i = 0; i < choices->count(); ++i)
                checkText(widget, choices->itemText(i));
        }
        if (const auto* table = qobject_cast<const QTableWidget*>(&widget)) {
            for (int i = 0; i < table->columnCount(); ++i)
                checkText(widget, table->model()->headerData(i, Qt::Horizontal).toString());
        }
        if (const auto* panel = qobject_cast<const QPlainTextEdit*>(&widget)) {
            // ResultsDisplay puts the time before each message
            static const QRegularExpression time(R"(^\[\d\d:\d\d:\d\d\] )");
            for (QString line : panel->toPlainText().split('\n'))
                checkText(widget, line.remove(time));
        }
    }

    // Every letter has to be between two marks
    void checkText(const QWidget& widget, const QString& text) {
        if (m_facts.data.contains(text))
            return;
        int depth = 0;
        for (const QChar character : text) {
            if (character == openingMark)
                ++depth;
            else if (character == closingMark)
                --depth;
            else if (depth == 0 && character.isLetter()) {
                add(QString("%1 has a text that does not come from tr(): %2")
                        .arg(widget.metaObject()->className(), text));
                return;
            }
        }
    }

    QWidget& m_page;
    const PageFacts& m_facts;
    PageReport m_report;
};

} // namespace

static bool isInSpanish(const MarkingTranslator::Text& text) {
    static const auto catalogues = [] {
        std::vector<std::unique_ptr<QTranslator>> loaded;
        const QDir folder(":/translations");
        for (const QString& file : folder.entryList({"*_es.qm"})) {
            loaded.push_back(std::make_unique<QTranslator>());
            REQUIRE(loaded.back()->load(folder.filePath(file)));
        }
        return loaded;
    }();
    return std::any_of(catalogues.begin(), catalogues.end(), [&text](const auto& catalogue) {
        return !catalogue->translate(text.first.constData(), text.second.constData()).isEmpty();
    });
}

static PageReport check(const std::function<QWidget*()>& create, const std::function<void(QWidget&)>& use,
                        const PageFacts& facts) {
    const MarkingTranslator translator;
    const LocaleChange locale(QLocale("es"));
    const std::unique_ptr<QWidget> page(create());
    REQUIRE(page);
    use(*page);
    PageReport report = PageCheck(*page, facts).run();
    for (const auto& text : translator.texts()) {
        if (!isInSpanish(text))
            report.problems += "There is no Spanish for: " + text.second.toStdString() + "\n";
    }
    return report;
}

PageReport checkPage(const std::function<QWidget*()>& create, const PageFacts& facts) {
    return check(create, [](QWidget&) {}, facts);
}

template <typename Entry>
static PageReport checkEntry(const char* name, const UsePage& use, const PageFacts& facts,
                             const std::function<QWidget*(const Entry&, Scene&)>& create) {
    Scene scene;
    const auto createByName = [&]() -> QWidget* {
        for (const Entry& entry : Registered<Entry>::all()) {
            if (name == QByteArray(entry.name))
                return create(entry, scene);
        }
        return nullptr;
    };
    const auto useWithScene = [&](QWidget& page) {
        if (use)
            use(scene, page);
    };
    return check(createByName, useWithScene, facts);
}

PageReport checkTab(const char* name, const UsePage& use, const PageFacts& facts) {
    return checkEntry<TabEntry>(name, use, facts, [](const TabEntry& entry, Scene& scene) {
        return entry.create(scene.services, scene.window);
    });
}

PageReport checkDialog(const char* name, const UsePage& use, const PageFacts& facts) {
    return checkEntry<DialogEntry>(name, use, facts, [](const DialogEntry& entry, Scene& scene) {
        return entry.create(scene.services, scene.window, &scene.window);
    });
}

} // namespace test_support
