#include <doctest/doctest.h>

#include "tests/cli/support/cli.h"

namespace fs = std::filesystem;
using test_support::check;
using test_support::Playground;

static const char notFinished[] = "this version finds none, even if there are. See docs/guia/duplicados.md";

TEST_CASE("it does not say that there are no copies when there are") {
    const Playground folder;
    check({
        {{"dedupe", "a"}, 1, "", notFinished},
        {{"dedupe", "b"}, 1, "", notFinished},
        {{"dedupe", "a", "--min-size=0"}, 1, "", notFinished},
        {{"dedupe", "a", "--action=simulate"}, 1, "", notFinished},
        {{"dedupe", "a", "--json"}, 1, "", notFinished},
    });
}

TEST_CASE("acting on the copies is off, even with permission to delete") {
    test_support::setVariable("DISKSENSE_ALLOW_DELETE", "1");
    const Playground folder;
    check({
        {{"dedupe", "a", "--action=hardlink"}, 1, "", "dedupe --action=hardlink is off in this version"},
        {{"dedupe", "--action=hardlink", "a"}, 1, "", "dedupe --action=hardlink is off in this version"},
        {{"dedupe", "a", "--action=move"}, 1, "", "dedupe --action=move is off in this version"},
        {{"dedupe", "a", "--action=delete"}, 1, "", "dedupe --action=delete is off in this version"},
        {{"dedupe", "a", "--action", "delete"}, 1, "", "See docs/guia/duplicados.md"},
    });
    CHECK(fs::hard_link_count("a/one.bin") == 1);
}

TEST_CASE("wrong arguments are an error that names them") {
    const Playground folder;
    check({
        {{"dedupe"}, 2, "", "folder is required"},
        {{"dedupe", "a", "--action=borrar"}, 2, "", "--action: borrar"},
        {{"dedupe", "a", "--action=DELETE"}, 2, "", "--action: DELETE"},
        {{"dedupe", "a", "--action="}, 2, "", "--action= has no value"},
        {{"dedupe", "a", "--action"}, 2, "", "--action: 1 required value"},
        {{"dedupe", "a", "--accion=hardlink"}, 2, "", "--accion=hardlink"},
        {{"dedupe", "a", "--min-size=-5"}, 2, "", "--min-size: \"-5\" is not a whole number"},
        {{"dedupe", "a", "--min-size=10abc"}, 2, "", "--min-size: \"10abc\""},
        {{"dedupe", "a", "--min-size=abc"}, 2, "", "--min-size: \"abc\""},
        {{"dedupe", "a", "--min-size=0x10"}, 2, "", "--min-size: \"0x10\""},
        {{"dedupe", "a", "--min-size=1.5"}, 2, "", "--min-size: \"1.5\""},
        {{"dedupe", "a", "--min-size=18446744073709551616"}, 2, "", "--min-size: \"18446744073709551616\""},
        {{"dedupe", "a", "--min-size="}, 2, "", "--min-size= has no value"},
        {{"dedupe", "--min-size=", "a"}, 2, "", "--min-size= has no value"},
        {{"dedupe", "a", "--min-size=1", "--min-size=2"}, 2, "", "--min-size"},
    });
}

TEST_CASE("a folder that it cannot read is an error") {
    const Playground folder;
    check({{{"dedupe", "/not/there"}, 1, "", "/not/there cannot be read"}});
}
