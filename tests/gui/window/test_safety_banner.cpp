#include <doctest/doctest.h>

#include "tests/gui/support/gui_support.h"
#include "window/safety_banner.h"

static std::string banner() { return test_support::Scene().window.findChild<SafetyBanner*>()->text().toStdString(); }

TEST_CASE("the banner says what happens with the files, and follows what the program can do") {
    test_support::unsetVariable("DISKSENSE_ALLOW_DELETE");
    CHECK(banner() == "Safe mode: no file is deleted for good.");

    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    CHECK(banner() == "Safe mode is off: files can be deleted for good, because DISKSENSE_ALLOW_DELETE is set.");
}
