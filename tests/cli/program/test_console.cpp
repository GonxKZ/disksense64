#include <doctest/doctest.h>

#include <sstream>

#include "apps/DiskSense.Cli/console.h"

TEST_CASE("a warning that the console does not write takes the place of the progress") {
    std::ostringstream out;
    std::ostringstream err;
    cli::Console console(out, err, true);

    console.progress("a");
    CHECK(err.str() == "a\r"); // the scanner writes its warnings by itself, from where this leaves the cursor

    console.progress("b");
    CHECK(err.str() == "a\r \rb\r");
}
