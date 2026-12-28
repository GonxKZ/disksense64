#include <doctest/doctest.h>

#include "platform/util/paths.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;
using test_support::setVariable;
using test_support::unsetVariable;

#ifndef _WIN32

TEST_CASE("the data goes where XDG_DATA_HOME says") {
    setVariable("XDG_DATA_HOME", "/somewhere/data");
    CHECK(platform::data_folder() == fs::path("/somewhere/data/disksense64"));
}

TEST_CASE("without XDG_DATA_HOME, or if it is not absolute, it goes to the home of the person") {
    setVariable("HOME", "/home/someone");
    unsetVariable("XDG_DATA_HOME");
    CHECK(platform::data_folder() == fs::path("/home/someone/.local/share/disksense64"));

    setVariable("XDG_DATA_HOME", "relative/folder");
    CHECK(platform::data_folder() == fs::path("/home/someone/.local/share/disksense64"));
}

#endif

TEST_CASE("a path goes to text and comes back, whatever its name has") {
    const std::string text = "folder/Canción de cuña 漢字.txt";
    CHECK(platform::path_to_utf8(platform::path_from_utf8(text)) == text);
    CHECK(platform::path_from_utf8(text).filename().native().size() == (sizeof(wchar_t) == 2 ? 22U : 28U));
#ifndef _WIN32
    // Linux admits any bytes
    CHECK(platform::path_to_utf8(platform::path_from_utf8("a\xff\nb")) == "a\xff\nb");
#endif
}

TEST_CASE("it never depends on the folder where the program starts") {
    unsetVariable("XDG_DATA_HOME");
    unsetVariable("HOME");
    const fs::path folder = platform::data_folder();
    CHECK((folder.empty() || folder.is_absolute()));
}
