#include <doctest/doctest.h>

#include "apps/DiskSense.Cli/options.h"

// What a command would get from --quarantine, the only option that can go with a value or without it. It is off, so no
// command looks at that value yet.
static std::optional<std::string> quarantineIn(const std::vector<std::string>& arguments) {
    std::string folder;
    std::optional<std::string> quarantine;
    cli::Options options("DiskSense.Cli cleanup", "", {});
    options.optionalArgument("folder", folder, "");
    options.optionalText("--quarantine", "folder", quarantine, "");
    CHECK(options.parse(arguments));
    CHECK(folder == "a");
    return quarantine;
}

TEST_CASE("a value that can be left out is read as it is typed") {
    CHECK(quarantineIn({"a"}) == std::nullopt);
    CHECK(quarantineIn({"--quarantine", "a"}) == "");
    for (const std::string value : {"q", "a=b", "a b", " ", "[]", "[a]", "[[aa]]", "[a,b]", "'q'", "\"q\"", "a\\nb",
                                    "%%", "./{}", "true", "false", "0", "1", "-1", "--json"}) {
        CAPTURE(value);
        CHECK(quarantineIn({"a", "--quarantine=" + value}) == value);
    }
}

TEST_CASE("\"{}\" is not the same as leaving the value out") {
    bool json = false;
    bool simulate = false;
    std::optional<std::string> quarantine;
    std::string undo;
    cli::Options options("DiskSense.Cli cleanup", "", {});
    options.flag("--json", json, "");
    options.yesNo("--simulate", simulate, "");
    options.optionalText("--quarantine", "folder", quarantine, "");
    options.text("--undo-quarantine", "folder", undo, "");
    for (const std::string name : {"--json", "--simulate", "--quarantine", "--help"}) {
        CAPTURE(name);
        CHECK_THROWS_WITH_AS(options.parse({name + "={}"}), (name + ": \"{}\" is not expected").c_str(), cli::Misuse);
    }
    // This one always has a value, so there is nothing to confuse it with
    CHECK(options.parse({"--undo-quarantine={}"}));
    CHECK(undo == "{}");
}
