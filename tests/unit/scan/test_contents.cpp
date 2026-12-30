#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "libs/chash/blake3.h"
#include "tests/unit/scan/scan_support.h"

using test_support::scanFolder;
using test_support::TemporaryFolder;
using test_support::writeFile;
using Hash = std::vector<uint8_t>;

// What a scan knows of a file with this content, with its two hashes
static FileEntry read(const std::string& content) {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", content);
    ScanOptions options;
    options.computeHeadTail = true;
    options.computeFullHash = true;
    const auto scan = scanFolder(folder.path(), options);
    REQUIRE(scan.report.state == ScanReport::State::Completed);
    return scan.files.at("file");
}

static Hash blake3(const std::string& content) {
    BLAKE3_HASH_STATE state;
    blake3_hash_init(&state);
    blake3_hash_update(&state, content.data(), content.size());
    Hash hash(BLAKE3_OUT_LEN);
    blake3_hash_finalize(&state, hash.data(), hash.size());
    return hash;
}

static std::string differentAt(std::string content, size_t begin, size_t end) {
    return content.replace(begin, end - begin, end - begin, '!');
}

TEST_CASE("two files that differ in one byte never share the hash of their contents") {
    // Around the sizes where the reading is cut in parts
    for (const size_t size : {1, 16383, 16384, 16385, 32768, 32769, 65535, 65536, 65537, 200000}) {
        const std::string content(size, 'a');
        const FileEntry original = read(content);
        CHECK(original.contentHash == blake3(content));

        for (const size_t place : {size_t{0}, size / 2, size - 1}) {
            CAPTURE(size);
            CAPTURE(place);
            const FileEntry other = read(differentAt(content, place, place + 1));
            CHECK(other.contentHash != original.contentHash);
            // The signature only sees both ends, so it does not prove that two files are the same
            const bool isSeen = place < 16384 || place + 16384 >= size;
            CHECK((other.headTail16 != original.headTail16) == isSeen);
        }
    }
}

TEST_CASE("documents that the program took for the same one are different") {
    const std::string invoice(9000, '1');
    const std::string will(5000, 'A');
    const std::string text(20100, 'x');
    const std::string video(102400, 'v');
    const std::string backup(200000, 'x');
    const std::vector<std::pair<std::string, std::string>> pairs = {
        {invoice, std::string(9000, '2')},
        {invoice, std::string(9000, 'T')},
        {will, std::string(5000, 'B')},
        {text, differentAt(text, 20000, 20100)},
        {video, differentAt(video, 70 * 1024, 80 * 1024)},
        {backup, differentAt(backup, 196608, 200000)},
        {backup, differentAt(backup, 50000, 50001)},
    };
    for (const auto& [one, another] : pairs) {
        CAPTURE(one.size());
        CHECK(read(one).contentHash != read(another).contentHash);
    }
}

TEST_CASE("the signature tells apart two sizes with the same ends") {
    const std::string ends(16384, 'a');
    CHECK(read(ends + ends).headTail16 != read(ends + "in the middle" + ends).headTail16);
}

TEST_CASE("two copies have the same hashes") {
    const FileEntry one = read(std::string(100000, 'c'));
    const FileEntry copy = read(std::string(100000, 'c'));
    CHECK(one.contentHash == copy.contentHash);
    CHECK(one.headTail16 == copy.headTail16);
}

TEST_CASE("an empty file has no hashes, because there is nothing to compare") {
    const FileEntry empty = read("");
    CHECK_FALSE(empty.contentHash);
    CHECK_FALSE(empty.headTail16);
}

TEST_CASE("the contents are only read when somebody asks for a hash") {
    TemporaryFolder folder;
    writeFile(folder.path() / "file", "content");
    ScanOptions options;

    options.computeHeadTail = false;
    CHECK_FALSE(scanFolder(folder.path(), options).files.at("file").headTail16);
    CHECK_FALSE(scanFolder(folder.path(), options).files.at("file").contentHash);
    options.computeHeadTail = true;
    CHECK(scanFolder(folder.path(), options).files.at("file").headTail16);
    CHECK_FALSE(scanFolder(folder.path(), options).files.at("file").contentHash);
}
