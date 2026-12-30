#include <doctest/doctest.h>

#include "core/report/text.h"

using report::toBase64;
using report::toUtf8;

TEST_CASE("text that is already UTF-8 stays as it is") {
    for (const char* text : {"", "plain", "ñandú", "漢字", "😀", "\u007F", "\u0080", "\u07FF", "\u0800", "\uD7FF",
                             "\uE000", "\uFFFF", "\U00010000", "\U0010FFFF"}) {
        CAPTURE(text);
        CHECK(toUtf8(text) == text);
    }
}

TEST_CASE("each byte that is not UTF-8 becomes a U+FFFD, and what is around it stays") {
    CHECK(toUtf8("a\xFF"
                 "b") == "a\uFFFDb");
    CHECK(toUtf8("caf\xE9") == "caf\uFFFD");
    CHECK(toUtf8("\xE9ñ") == "\uFFFDñ");
    CHECK(toUtf8("ñ\xC3") == "ñ\uFFFD");         // cut in half
    CHECK(toUtf8("\xE2\x82") == "\uFFFD\uFFFD"); // two bytes of the three of the euro sign
    CHECK(toUtf8("\xC0\xAF") == "\uFFFD\uFFFD"); // a slash written with more bytes than it needs
    CHECK(toUtf8("\xE0\x9F\xBF") == "\uFFFD\uFFFD\uFFFD");
    CHECK(toUtf8("\xF0\x8F\xBF\xBF") == "\uFFFD\uFFFD\uFFFD\uFFFD");
    CHECK(toUtf8("\xED\xA0\x80") == "\uFFFD\uFFFD\uFFFD");           // half of a pair of UTF-16
    CHECK(toUtf8("\xF4\x90\x80\x80") == "\uFFFD\uFFFD\uFFFD\uFFFD"); // beyond the last character
}

TEST_CASE("Base64, with the examples of RFC 4648") {
    CHECK(toBase64("") == "");
    CHECK(toBase64("f") == "Zg==");
    CHECK(toBase64("fo") == "Zm8=");
    CHECK(toBase64("foo") == "Zm9v");
    CHECK(toBase64("foob") == "Zm9vYg==");
    CHECK(toBase64("fooba") == "Zm9vYmE=");
    CHECK(toBase64("foobar") == "Zm9vYmFy");
    CHECK(toBase64("\xFF\xFE\xFD") == "//79");
}
