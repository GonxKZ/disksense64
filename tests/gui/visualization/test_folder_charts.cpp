#include <doctest/doctest.h>

#include <map>

#include "tabs/visualization/folder_charts.h"

// The charts by the text of each piece
static std::map<std::string, double> pieces(const ChartData& data) {
    std::map<std::string, double> found;
    for (const ChartData::DataPoint& point : data.dataPoints())
        found[point.label.toStdString()] += point.value;
    return found;
}

using Pieces = std::map<std::string, double>;

TEST_CASE("the size of a type adds up all its files, and the filter leaves out the others") {
    const QDate today(2026, 3, 31);
    const std::vector<FoundFile> files = {
        {"a.JPG", 10, today}, {"b.jpg", 5, today}, {"notes.txt", 1, today}, {"README", 2, today}};

    CHECK(pieces(sizeByType(files, "")) == Pieces{{"(none)", 2}, {"jpg", 15}, {"txt", 1}});
    CHECK(pieces(sizeByType(files, "B.J")) == Pieces{{"jpg", 5}});
    CHECK(pieces(sizeByType(files, "nothing like this")).empty());
}

TEST_CASE("the size by month has the last twelve months, and what is older goes to the first one") {
    // Some months have no 31st, and none of them can be missing
    const QDate today(2026, 3, 31);
    const std::vector<FoundFile> files = {{"now", 1, today},
                                          {"february", 2, QDate(2026, 2, 1)},
                                          {"eleven months ago", 4, QDate(2025, 4, 30)},
                                          {"a year ago", 8, QDate(2025, 3, 31)},
                                          {"long ago", 16, QDate(1999, 1, 1)},
                                          {"in the future", 32, QDate(2027, 1, 1)},
                                          {"of an unknown date", 64, QDate()}};

    const auto points = sizeByMonth(files, "", today).dataPoints();

    REQUIRE(points.size() == 12);
    CHECK(points.front().label.toStdString() == "Apr");
    CHECK(points.back().label.toStdString() == "Mar");
    CHECK(points[11].value == 1 + 32);
    CHECK(points[10].value == 2);
    CHECK(points[0].value == 4 + 8 + 16 + 64);
}

static FileEntry entryOf(const std::string& path, uint64_t size) {
    FileEntry entry;
    entry.fullPath = path;
    entry.sizeLogical = size;
    return entry;
}

TEST_CASE("the map only has the files of the folder, and its largest thousand") {
    LSMIndex index{""};
    for (int i = 1; i <= 1500; ++i)
        index.put(entryOf("/data/" + std::to_string(i), static_cast<uint64_t>(i)));
    index.put(entryOf("/data old/file", 1 << 30));

    const auto map = mapOf(index, "/data");

    REQUIRE(map);
    uint64_t expected = 0;
    for (uint64_t size = 501; size <= 1500; ++size)
        expected += size;
    CHECK(map->totalSize == expected);
    CHECK(mapOf(index, "/another")->children.empty());
}
