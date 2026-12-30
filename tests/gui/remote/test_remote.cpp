#include <doctest/doctest.h>

#include <QLineEdit>

#include "tests/gui/support/page_check.h"

using test_support::Scene;

// Instead of connecting, it does what the other computer would: it gives the order to a shell
static const char* const ssh = R"(
while [ "$1" != -- ]; do shift; done
[ "$2" = ana@server ] || { echo "ssh: Could not resolve hostname $2" >&2; exit 255; }
cd "$OTHER_COMPUTER" && exec /bin/sh -c "$3"
)";

// Asks for the folder and gives what the panel says when it ends
static std::string readFolder(const Scene& scene, const std::string& host, const std::string& path) {
    test_support::replaceProgram("ssh", ssh);
    test_support::setVariable("OTHER_COMPUTER", scene.folder.path().string());
    const QWidget& tab = scene.tab("remote");
    test_support::field<QLineEdit>(tab, "Host (user@host):").setText(QString::fromStdString(host));
    test_support::field<QLineEdit>(tab, "Path:").setText(QString::fromStdString(path));
    QPushButton* read = test_support::button(tab, "Scan Remote (SSH)");
    read->click();
    test_support::waitUntil([&] { return read->isEnabled(); });
    return test_support::results(tab);
}

TEST_CASE("it counts the files of the folder") {
    const Scene scene;
    test_support::writeFile(scene.files / "one.bin", std::string(1000, 'a'));
    test_support::writeFile(scene.files / "sub" / "two\n2000.bin", std::string(1048, 'a'));

    CHECK(readFolder(scene, "ana@server", scene.files.string()) == doctest::Contains("Files: 2, Total size: 2.0 kB"));
    CHECK(test_support::progress(scene.tab("remote")) == "Finished");
}

TEST_CASE("the name of a folder is never an order for the other computer") {
    const Scene scene;
    for (const char* name : {"it's here", "$(touch pwned)", "'; touch pwned; '", "-delete", "a b\\"}) {
        CAPTURE(name);
        const auto folder = scene.folder.path() / name;
        test_support::writeFile(folder / "one.bin", "mine");

        CHECK(readFolder(scene, "ana@server", name) == doctest::Contains("Files: 1, Total size: 4 bytes"));

        CHECK(std::filesystem::exists(folder / "one.bin"));
        CHECK_FALSE(std::filesystem::exists(scene.folder.path() / "pwned"));
    }
}

TEST_CASE("the name of a computer is never an option of ssh") {
    const Scene scene;

    CHECK(readFolder(scene, "-oProxyCommand=touch pwned", "/") ==
          doctest::Contains("Could not resolve hostname -oProxyCommand=touch pwned"));

    CHECK_FALSE(std::filesystem::exists("pwned"));
}

TEST_CASE("a folder that cannot be read is not an empty one") {
    const Scene scene;

    const std::string missing = readFolder(scene, "ana@server", "/missing");
    CHECK(missing == doctest::Contains("/missing"));
    CHECK(missing.find("Files:") == std::string::npos);
    CHECK(test_support::progress(scene.tab("remote")) == "The folder could not be read whole");

    CHECK(readFolder(scene, "another", "/").find("Files:") == std::string::npos);
    std::filesystem::create_directories(scene.files);
    CHECK(readFolder(scene, "ana@server", scene.files.string()) == doctest::Contains("Files: 0, "));
}

TEST_CASE("without a host or without a path it does not try") {
    const Scene scene;

    CHECK(readFolder(scene, " ", "/") == "");
    CHECK(readFolder(scene, "ana@server", "") == "");
    CHECK(test_support::progress(scene.tab("remote")) == "Write the host and the path first.");
}

TEST_CASE("it can be used with the keyboard, with a screen reader and in Spanish") {
    const auto report = test_support::checkTab("remote", {}, {.readLater = {"Host (user@host):", "Path:"}});

    CHECK(report.problems == "");
    CHECK(report.controls == 4);
}
