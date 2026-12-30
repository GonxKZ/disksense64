#include <doctest/doctest.h>

#include <sstream>
#include <vector>

#include "core/report/file_list.h"

using report::FileList;
using report::Format;

static std::string written(Format format, const std::vector<std::pair<std::string, uint64_t>>& files) {
    std::ostringstream out;
    FileList list(out, format);
    for (const auto& [path, size] : files) {
        FileEntry entry;
        entry.fullPath = path;
        entry.sizeLogical = size;
        list.add(entry);
    }
    list.finish();
    return out.str();
}

TEST_CASE("JSON has a line for each file") {
    CHECK(written(Format::Json, {{"/a/notes.txt", 5}, {"/a/con\"comilla\n.txt", 0}}) == R"([
  {"path": "/a/notes.txt", "size": 5},
  {"path": "/a/con\"comilla\n.txt", "size": 0}
]
)");
    CHECK(written(Format::Json, {}) == "[]\n");
}

TEST_CASE("CSV has a header and quotes every path") {
    CHECK(written(Format::Csv, {{"/a/notes.txt", 5}, {"/a/\"uno\", dos\n.txt", 6}, {"/a/caf\xE9", 7}}) ==
          "path,size,path_base64\n"
          "\"/a/notes.txt\",5,\n"
          "\"/a/\"\"uno\"\", dos\n.txt\",6,\n"
          "\"/a/caf\uFFFD\",7,L2EvY2Fm6Q==\n");
    CHECK(written(Format::Csv, {}) == "path,size,path_base64\n");
}

TEST_CASE("the CSV gives no orders to a terminal, and still says what the name is") {
    CHECK(written(Format::Csv, {{"a\033[2J\u009Bb", 1}}) ==
          "path,size,path_base64\n\"a\uFFFD[2J\uFFFDb\",1,YRtbMkrCm2I=\n");
}
