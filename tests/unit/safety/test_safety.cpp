#include <doctest/doctest.h>

#include "core/safety/safety.h"
#include "tests/support/test_support.h"

static const char* const kVariable = "DISKSENSE_ALLOW_DELETE";

TEST_CASE("deleting is off until someone turns it on") {
    test_support::unsetVariable(kVariable);
    CHECK_FALSE(safety::deletion_allowed());
    CHECK(safety::prefer_quarantine());
}

TEST_CASE("only 1, yes and true turn it on") {
    for (const char* value : {"1", "yes", "Yes", "YES", "true", "True", "TRUE"}) {
        CAPTURE(value);
        test_support::setVariable(kVariable, value);
        CHECK(safety::deletion_allowed());
        CHECK_FALSE(safety::prefer_quarantine());
    }
}

TEST_CASE("any other text leaves it off, also if it starts like one of the three") {
    for (const char* value : {"", "0", "no", "false", "off", "todavía no", "tal vez", "y", "t", "yes please",
                              "yesterday", "truely", "10", "1 ", " 1", "yes\n"}) {
        CAPTURE(value);
        test_support::setVariable(kVariable, value);
        CHECK_FALSE(safety::deletion_allowed());
        CHECK(safety::prefer_quarantine());
    }
}
