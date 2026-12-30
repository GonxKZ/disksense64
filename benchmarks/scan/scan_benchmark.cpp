// Measures how fast the contents are hashed, and what each file costs in a scan. It creates the folder that it scans.
//
//   scan_benchmark [<number of files>] [<bytes in each file>]
//
// It counts the time of the processor and not the one of the clock, which depends more on what else the computer is
// doing. Windows is different: there std::clock() is the one of the clock. The files have just been written, so the
// system still has them in memory and the disk makes no difference.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "core/scan/scanner.h"
#include "libs/chash/blake3.h"
#include "libs/chash/sha256.h"
#include "tests/support/test_support.h"

namespace fs = std::filesystem;

// From the fastest round to the slowest one
static std::vector<double> processorSeconds(int rounds, const std::function<void()>& work) {
    std::vector<double> times;
    for (int i = 0; i < rounds; ++i) {
        const std::clock_t start = std::clock();
        work();
        times.push_back(static_cast<double>(std::clock() - start) / CLOCKS_PER_SEC);
    }
    std::sort(times.begin(), times.end());
    return times;
}

static void measureHash(const char* name, const std::vector<uint8_t>& content, const std::function<void()>& hash) {
    const double best = processorSeconds(7, hash).front();
    std::printf("%-8s %.3f GB/s\n", name, static_cast<double>(content.size()) / best / 1e9);
}

// Returns false if a round has not found every file
static bool measureScan(const char* name, int files, const std::function<int()>& scan) {
    bool isComplete = true;
    const auto times = processorSeconds(5, [&] { isComplete = scan() == files && isComplete; });
    std::printf("%-34s %5.1f us (%.1f to %.1f)\n", name, times[2] / files * 1e6, times.front() / files * 1e6,
                times.back() / files * 1e6);
    return isComplete;
}

int main(int argc, char** argv) {
    const int files = argc > 1 ? std::stoi(argv[1]) : 100000;
    const int bytes = argc > 2 ? std::stoi(argv[2]) : 4096;

    std::vector<uint8_t> content(std::min<size_t>(size_t{64} << 20, size_t{1} * files * bytes));
    for (size_t i = 0; i < content.size(); ++i)
        content[i] = static_cast<uint8_t>(i * 31);
    std::printf("Hash of %zu bytes, the best of 7 rounds:\n", content.size());
    measureHash("BLAKE3", content, [&] {
        BLAKE3_HASH_STATE state;
        blake3_hash_init(&state);
        blake3_hash_update(&state, content.data(), content.size());
        uint8_t hash[BLAKE3_OUT_LEN];
        blake3_hash_finalize(&state, hash, sizeof(hash));
    });
    measureHash("SHA-256", content, [&] {
        SHA256_CTX state;
        sha256_init(&state);
        sha256_update(&state, content.data(), content.size());
        uint8_t hash[SHA256_DIGEST_SIZE];
        sha256_final(&state, hash);
    });

    const test_support::TemporaryFolder folder;
    for (int i = 0; i < files; ++i)
        test_support::writeFile(folder.path() / std::to_string(i / 200) / std::to_string(i), std::string(bytes, 'x'));
    const auto scan = [&](bool withSignatures) {
        ScanOptions options;
        options.computeHeadTail = withSignatures;
        int found = 0;
        Scanner().scanVolume(folder.path().string(), options, [&](const ScanEvent&) { ++found; });
        return found;
    };
    std::printf("\n%d files of %d bytes, in folders of 200. For each file, in the middle one of 5 rounds:\n", files,
                bytes);
    // The least that a list of files with their sizes can cost
    bool isComplete = measureScan("asking the system for its size", files, [&] {
        int found = 0;
        for (const auto& entry : fs::recursive_directory_iterator(folder.path()))
            found += entry.is_regular_file() && entry.file_size() == static_cast<uintmax_t>(bytes);
        return found;
    });
    isComplete &= measureScan("a scan", files, [&] { return scan(false); });
    isComplete &= measureScan("a scan with signatures", files, [&] { return scan(true); });
    return isComplete ? 0 : 1;
}
