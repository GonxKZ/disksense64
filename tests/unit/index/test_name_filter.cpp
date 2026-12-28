#include <doctest/doctest.h>

#include "core/index/name_filter.h"

TEST_CASE("capitals and accents of the Latin alphabet do not count") {
    CHECK(foldText("ÁÉÍÓÚÜÑ áéíóúüñ") == "aeiouun aeiouun");
    CHECK(foldText("Crème BRÛLÉE, Straße, Łódź, İstanbul, Žižek, Ðorđe") ==
          "creme brulee, straße, lodz, istanbul, zizek, ðorde");
    CHECK(foldText("ÆØÅ Œuvre Þór ŊĲ") == "æoa œuvre þor ŋĳ");
    // The same word with the accents as characters of their own
    CHECK(foldText("Cafe\u0301 man\u0303ana") == "cafe manana");
}

TEST_CASE("the other characters and the bytes that are not text stay as they are") {
    CHECK(foldText("") == "");
    CHECK(foldText("Ωμέγα Дом 漢字 🙂 10 × 2 ÷ 5 € ¿?") == "Ωμέγα Дом 漢字 🙂 10 × 2 ÷ 5 € ¿?");
    CHECK(foldText("A\nB\0C"
                   "\x7F") == "a\nb");
    CHECK(foldText("caf\xE9 \xC3") == "caf\xE9 \xC3");         // Cut in half at the end
    CHECK(foldText("\xC3\x28 \xC3\xC3\xA9") == "\xC3\x28 \xC3" // The second byte is not the end of the first one
                                               "e");
}

TEST_CASE("only the last part of the path is the name") {
    const NameFilter notes("Notes", {});
    CHECK(notes.accepts("/a/my notes.txt"));
    CHECK(notes.accepts("NOTES"));
    CHECK_FALSE(notes.accepts("/notes/a.txt"));
    CHECK_FALSE(notes.accepts("/notes/"));
    CHECK_FALSE(notes.accepts(""));
    CHECK_FALSE(notes.isEmpty());
}

TEST_CASE("an extension is what comes after the dot, and a hidden file does not have one") {
    const NameFilter pictures("", {"jpg", "PNG", "tar.gz"});
    CHECK(pictures.accepts("/a/photo.JPG"));
    CHECK(pictures.accepts("/a/photo.old.png"));
    CHECK(pictures.accepts("/a/backup.tar.gz"));
    CHECK_FALSE(pictures.accepts("/a/photo.gz"));
    CHECK_FALSE(pictures.accepts("/a/.jpg"));
    CHECK_FALSE(pictures.accepts("/a/jpg"));
    CHECK_FALSE(pictures.accepts("/a/photo.jpg/readme"));
    CHECK_FALSE(pictures.isEmpty());
}

TEST_CASE("an empty filter accepts everything") {
    const NameFilter all("", {});
    CHECK(all.isEmpty());
    CHECK(all.accepts("/a/b"));
}
