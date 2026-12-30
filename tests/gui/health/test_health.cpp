#include <doctest/doctest.h>

#include "tests/gui/support/page_check.h"

using test_support::Scene;

// Presses the button and gives what the panel says when it ends
static std::string readDisks(const Scene& scene) {
    const QWidget& tab = scene.tab("health");
    QPushButton* read = test_support::button(tab, "Scan Disks (SMART)");
    read->click();
    CHECK_FALSE(read->isEnabled());
    test_support::waitUntil([&] { return read->isEnabled(); });
    return test_support::results(tab);
}

TEST_CASE("it shows what smartctl says about each disk") {
    test_support::replaceProgram("smartctl", R"(
if [ "$1" = --scan ]; then
    echo '/dev/sda -d sat # /dev/sda [SAT], ATA device'
    echo '/dev/nvme0 -d nvme # /dev/nvme0, NVMe device'
    exit 0
fi
[ "$*" = '-i -H -A /dev/sda' ] || [ "$*" = '-i -H -A /dev/nvme0' ] || exit 1
echo 'smartctl 7.4'
echo 'Device Model:     Disk of <b>'"$4"
echo 'SMART overall-health self-assessment test result: PASSED'
exit 4
)");

    const std::string found = readDisks(Scene());

    for (const char* line : {"Device: /dev/sda\n", "Device Model:     Disk of <b>/dev/sda\n", "test result: PASSED\n",
                             "Device: /dev/nvme0\n", "Disk of <b>/dev/nvme0\n"})
        CHECK(found == doctest::Contains(line));
    CHECK(found.find("smartctl 7.4") == std::string::npos);
}

TEST_CASE("when it cannot read a disk, it says what smartctl says") {
    test_support::replaceProgram("smartctl", R"(
if [ "$1" = --scan ]; then echo '/dev/sda -d scsi # /dev/sda, SCSI device'; exit 0; fi
echo 'smartctl 7.4'
echo 'Smartctl open device: /dev/sda failed: Permission denied'
exit 2
)");

    CHECK(readDisks(Scene()) == doctest::Contains("Smartctl open device: /dev/sda failed: Permission denied"));
}

TEST_CASE("without smartctl, or without disks, it says so") {
    test_support::replaceProgram("smartctl", "exit 0");
    CHECK(readDisks(Scene()) == doctest::Contains("smartctl has not found any disk."));

    test_support::setVariable("PATH", "/nowhere");
    CHECK(readDisks(Scene()) == doctest::Contains("smartctl could not be run: "));
}

TEST_CASE("a program that never ends can be cancelled, also by closing the window") {
    test_support::replaceProgram("smartctl", "exec sleep 600");
    const Scene scene;
    const QWidget& tab = scene.tab("health");
    test_support::button(tab, "Scan Disks (SMART)")->click();

    test_support::button(tab, "Cancel")->click();
    test_support::waitForProgress(tab, "Cancelled");

    test_support::button(tab, "Scan Disks (SMART)")->click();
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto report = test_support::checkTab("health");

    CHECK(report.problems == "");
    CHECK(report.controls == 2);
}
