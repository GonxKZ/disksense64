#include <doctest/doctest.h>

#include <algorithm>
#include <functional>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QSpinBox>
#include <QTimer>

#include "modules/frontend/widgets/chart_widget.h"
#include "tests/gui/support/gui_support.h"

using test_support::button;
using test_support::Scene;

namespace {

// A clock in the thread of the window. While the window is busy, or waits for something, it does not tick.
//
// This computer may have more to do than what it can, and that is not the fault of the window: the time that its
// thread has been ready and without a processor does not count.
class WindowClock {
public:
    WindowClock() {
        m_time.start();
        QObject::connect(&m_timer, &QTimer::timeout, [this] { tick(); });
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.start(5);
    }

    // The longest time without a tick, in milliseconds
    double longestSilence() {
        tick();
        return m_longest;
    }

private:
    // The second number of this file is the time without a processor, in nanoseconds
    static double timeWithoutProcessor() {
        QFile file("/proc/thread-self/schedstat");
        return file.open(QIODevice::ReadOnly) ? file.readAll().split(' ').value(1).toDouble() / 1e6 : 0;
    }

    void tick() {
        const double now = static_cast<double>(m_time.nsecsElapsed()) / 1e6;
        const double waited = timeWithoutProcessor();
        m_longest = std::max(m_longest, (now - m_last) - (waited - m_waited));
        m_last = now;
        m_waited = waited;
    }

    QElapsedTimer m_time;
    QTimer m_timer;
    double m_last = 0;
    double m_waited = timeWithoutProcessor();
    double m_longest = 0;
};

} // namespace

// The longest time, in milliseconds, that the window has not answered while somebody does this.
//
// If it is too long it tries again, twice at most. Another program can hold the disk or the memory for a moment, but
// what the window does wrong, it does every time.
static double longestSilence(const std::function<void()>& use) {
    double longest = 0;
    for (int attempt = 0; attempt < 3; ++attempt) {
        WindowClock clock;
        use();
        longest = clock.longestSilence();
        if (longest < 100)
            break;
    }
    return longest;
}

static std::filesystem::path createFiles(int count) {
    static const test_support::TemporaryFolder folder;
    for (int i = 0; i < count; ++i)
        test_support::writeFile(folder.path() / std::to_string(i / 500) / (std::to_string(i) + ".tmp"), "mine");
    return folder.path();
}

TEST_CASE("with 50,000 files the window always answers in less than 100 ms") {
    static const std::filesystem::path files = createFiles(50000);
    Scene scene;
    scene.window.show();
    QCoreApplication::processEvents();

    SUBCASE("while it scans and draws the map") {
        const double silence = longestSilence([&] {
            test_support::scanFolder(scene, files);
            scene.window.showTab("visualization");
            test_support::waitUntil([&] { return scene.services.tasks.children().isEmpty(); });
        });
        CHECK(silence < 100);
        CHECK(test_support::results(scene.tab("duplicates")) == doctest::Contains("Finished: 50,000 files, "));
    }

    SUBCASE("while it looks for duplicates") {
        test_support::scanFolder(scene, files);
        const QWidget& tab = scene.tab("duplicates");
        test_support::field<QSpinBox>(tab, "Min size (KB):").setValue(0);
        const double silence = longestSilence([&] {
            button(tab, "Find Duplicates")->click();
            test_support::waitUntil([&] { return button(tab, "Find Duplicates")->isEnabled(); });
        });
        CHECK(silence < 100);
    }

    SUBCASE("while the filter of the charts is written") {
        const QWidget& tab = scene.tab("visualization");
        scene.window.showTab("visualization");
        test_support::writeFolder(tab, files);
        const Chart* chart = tab.findChild<Chart*>();
        auto& filter = test_support::field<QLineEdit>(tab, "Filter:");
        const double silence = longestSilence([&] {
            filter.clear();
            QPushButton* generate = button(tab, "Generate Visualization");
            generate->click();
            test_support::waitUntil([&] { return generate->isEnabled() && chart->data().count() == 1; });
            for (const char* text : {"4", "49", "499", "4999", "49999", "49999x"})
                filter.setText(text);
            test_support::waitUntil([&] { return chart->data().count() == 0; });
        });
        CHECK(silence < 100);
    }

    SUBCASE("while it looks for the largest files and for what is left over") {
        const double silence = longestSilence([&] {
            for (const auto& [name, start] : {std::pair("top_files", "Analyze Top Files"), {"residue", "Analyze"}}) {
                const QWidget& tab = scene.tab(name);
                scene.window.showTab(name);
                test_support::writeFolder(tab, files);
                button(tab, start)->click();
                test_support::waitUntil([&] { return button(tab, start)->isEnabled(); });
            }
        });
        CHECK(silence < 100);
    }
}
