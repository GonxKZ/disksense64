// Measures how long the index takes to save a scan and to answer, and what it takes up on the disk and in memory.
// The files are made up: always the same ones, with paths as long as those of /usr.
//
//   index_benchmark [<number of files>]

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

#ifndef _WIN32
#include <sys/resource.h>
#endif

#include "core/index/file_index.h"
#include "tests/support/test_support.h"

static bool isRight = true;

// Runs the work, writes how long it takes and checks that it finds what it should
template <class Work> static void measure(const char* name, size_t expected, const Work& work) {
    const auto start = std::chrono::steady_clock::now();
    const std::clock_t processor = std::clock();
    const size_t found = work();
    const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;
    std::printf("%-46s %9.3f s  %9.3f s of processor  %8zu files\n", name, time.count(),
                static_cast<double>(std::clock() - processor) / CLOCKS_PER_SEC, found);
    if (found != expected) {
        std::printf("    it should have found %zu\n", expected);
        isRight = false;
    }
}

static void check(const IndexError& error) {
    if (error) {
        std::printf("    %s\n", error.reason.c_str());
        isRight = false;
    }
}

// Scrambles the number of a file (splitmix64), so that sizes and names do not follow any order
static uint64_t scramble(uint64_t value) {
    value += 0x9E3779B97F4A7C15;
    value = (value ^ value >> 30) * 0xBF58476D1CE4E5B9;
    value = (value ^ value >> 27) * 0x94D049BB133111EB;
    return value ^ value >> 31;
}

static constexpr const char* kWords[] = {"documents", "photos", "invoice", "module",
                                         "report",    "backup", "video",   "test"};
static constexpr const char* kExtensions[] = {"txt", "jpg", "pdf", "cpp", "json", "mp4", "o", "PNG"};
static constexpr size_t kFilesPerFolder = 9;
static constexpr size_t kFilesPerProject = 50 * 50 * kFilesPerFolder;

static std::string word(size_t number) { return kWords[scramble(number) % 8] + std::to_string(number); }

static std::string project(size_t number) { return "/home/ana/" + word(number); }

static FileEntry file(size_t number) {
    const uint64_t random = scramble(number);
    const uint64_t magnitude = 1ull << random % 24;
    FileEntry entry(1, 1000000 + number, 0, magnitude + (random >> 8) % magnitude);
    const size_t folder = number / kFilesPerFolder;
    entry.fullPath = project(number / kFilesPerProject) + '/' + word(folder / 50 % 50) + '/' + word(folder % 50) + '/' +
                     kWords[random >> 20 & 7] + '_' + std::to_string(number) + '.' + kExtensions[random >> 40 & 7];
    entry.sizeOnDisk = (entry.sizeLogical + 4095) / 4096 * 4096;
    const uint64_t date = 133000000000000000 + random % 1000000000000000;
    entry.timestamps.creationTime = date;
    entry.timestamps.lastWriteTime = date;
    entry.timestamps.lastAccessTime = date;
    entry.timestamps.changeTime = date;
    entry.headTail16 = std::vector<uint8_t>(32, static_cast<uint8_t>(random));
    return entry;
}

static size_t count(const FileIndex& index, const FileQuery& query) {
    size_t found = 0;
    check(index.find(query, [&](const FileEntry&) { return ++found; }));
    return found;
}

int main(int argc, char** argv) {
    const size_t files = argc > 1 ? std::stoul(argv[1]) : 1000000;
    const test_support::TemporaryFolder folder;

    const auto scan = [&](size_t first) {
        FileIndex index(folder.path());
        check(index.beginScan("/home"));
        for (size_t i = first; i < files; ++i)
            check(index.put(file(i)));
        check(index.finishScan());
        std::vector<ScanRecord> scans;
        check(index.scans("/home", scans));
        return static_cast<size_t>(scans.back().files);
    };
    measure("First scan", files, [&] { return scan(0); });
    const size_t gone = files / 10;
    measure("Same scan, with a tenth of the files gone", files - gone, [&] { return scan(gone); });

    const FileIndex index(folder.path());
    const std::string last = project((files - 1) / kFilesPerProject);
    size_t inProject = 0;
    size_t named = 0;
    size_t size = 0;
    for (size_t i = gone; i < files; ++i) {
        const FileEntry entry = file(i);
        inProject += entry.fullPath.starts_with(last + '/');
        named += entry.fullPath.find("/report_") != std::string::npos;
        size += entry.fullPath.size();
    }
    measure("Read everything, by path", files - gone, [&] { return count(index, {}); });
    measure("Read one folder", inProject, [&] { return count(index, {.folder = last}); });
    const auto largest = [&](const std::string& where) {
        return count(index, {.folder = where, .order = FileOrder::Size, .descending = true, .limit = 100});
    };
    measure("The 100 largest", 100, [&] { return largest(""); });
    measure("The 100 largest of the folder with all of them", 100, [&] { return largest("/home"); });
    measure("The 100 largest of one folder", 100, [&] { return largest(last); });
    measure("Search a name that only one file has", 1,
            [&] { return count(index, {.name = '_' + std::to_string(files - 1) + '.', .order = FileOrder::Size}); });
    measure("Search a name that an eighth of them have", named,
            [&] { return count(index, {.name = "REPORT_", .order = FileOrder::Modified, .descending = true}); });
    const auto repeated = [&](const std::string& where) {
        const FileQuery query = {.folder = where, .minSize = 1, .repeatedSize = true, .order = FileOrder::Size};
        size_t alone = 0;
        size_t sameAsLast = 0;
        uint64_t lastSize = 0;
        check(index.find(query, [&](const FileEntry& entry) {
            alone += entry.sizeLogical != lastSize && sameAsLast == 1;
            sameAsLast = entry.sizeLogical == lastSize ? sameAsLast + 1 : 1;
            lastSize = entry.sizeLogical;
            return true;
        }));
        return alone;
    };
    measure("Sizes that are repeated, none on its own", 0, [&] { return repeated(""); });
    measure("Sizes that are repeated in one folder", 0, [&] { return repeated(last); });

    const double bytes = static_cast<double>(std::filesystem::file_size(folder.path() / "index.sqlite"));
    std::printf("The file takes up %.1f MB: %.0f bytes per file, with paths of %.0f bytes\n", bytes / 1e6,
                bytes / files, static_cast<double>(size) / (files - gone));
#ifndef _WIN32
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    std::printf("The program has used up to %.0f MB of memory\n", usage.ru_maxrss / 1e3);
#endif
    return isRight ? 0 : 1;
}
