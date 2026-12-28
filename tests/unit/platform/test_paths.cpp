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

TEST_CASE("it never depends on the folder where the program starts") {
    unsetVariable("XDG_DATA_HOME");
    unsetVariable("HOME");
    const fs::path folder = platform::data_folder();
    CHECK((folder.empty() || folder.is_absolute()));
}
