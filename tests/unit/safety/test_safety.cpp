#include <doctest/doctest.h>

#include "core/safety/safety.h"
#include "tests/support/test_support.h"

static const char* const kVariable = "DISKSENSE_ALLOW_DELETE";

TEST_CASE("deleting is off until someone turns it on") {
    test_support::unsetVariable(kVariable);
    CHECK_FALSE(safety::deletion_allowed());
    CHECK(safety::prefer_quarantine());
}

TEST_CASE("only yes, true and 1 turn it on") {
    for (const char* value : {"1", "yes", "Yes", "true", "TRUE"}) {
        CAPTURE(value);
        test_support::setVariable(kVariable, value);
        CHECK(safety::deletion_allowed());
        CHECK_FALSE(safety::prefer_quarantine());
    }
    for (const char* value : {"", "0", "no", "false", "off"}) {
        CAPTURE(value);
        test_support::setVariable(kVariable, value);
        CHECK_FALSE(safety::deletion_allowed());
    }
}
