#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <sstream>

#include "core/report/json_writer.h"

using report::JsonWriter;

static std::string written(std::string_view text) {
    std::ostringstream out;
    JsonWriter(out).value(text);
    return out.str();
}

TEST_CASE("an object has a field per line, and each element of a list has its own") {
    std::ostringstream out;
    JsonWriter json(out);

    json.beginObject();
    json.field("folder", "/a");
    json.field("simulated", true);
    json.key("groups");
    json.beginArray();
    json.beginObject();
    json.field("size", 5);
    json.key("files");
    json.beginArray();
    json.value("one");
    json.value("two");
    json.endArray();
    json.endObject();
    json.beginObject();
    json.endObject();
    json.endArray();
    json.key("nothing");
    json.beginArray();
    json.endArray();
    json.endObject();

    CHECK(out.str() == R"({
  "folder": "/a",
  "simulated": true,
  "groups": [
    {"size": 5, "files": ["one", "two"]},
    {}
  ],
  "nothing": []
}
)");
}

TEST_CASE("whole numbers keep all their digits") {
    std::ostringstream out;
    JsonWriter json(out);
    json.beginArray();
    json.value(std::numeric_limits<uint64_t>::max());
    json.value(std::numeric_limits<int64_t>::min());
    json.value(false);
    json.endArray();
    CHECK(out.str() == "[\n  18446744073709551615,\n  -9223372036854775808,\n  false\n]\n");
}

TEST_CASE("the text is quoted, and no control character goes out as it is") {
    CHECK(written("a\"b\\c/d") == R"("a\"b\\c/d")"
                                  "\n");
    CHECK(written("one\ntwo\ttab\rreturn") == R"("one\ntwo\ttab\rreturn")"
                                              "\n");
    CHECK(written("ñ 漢 😀") == "\"ñ 漢 😀\"\n");
    // ESC and U+009B give orders to a terminal
    CHECK(written("\033[2J \u009B2J \x01 \x7F") == R"("\u001b[2J \u009b2J \u0001 \u007f")"
                                                   "\n");
}

TEST_CASE("a path that is not UTF-8 also gives its exact bytes") {
    std::ostringstream out;
    JsonWriter json(out);
    json.beginObject();
    json.path("path", "/a/caf\xE9");
    json.path("folder", "/a/café");
    json.endObject();
    CHECK(out.str() == R"({
  "path": "/a/caf�",
  "path_base64": "L2EvY2Fm6Q==",
  "folder": "/a/café"
}
)");
}
