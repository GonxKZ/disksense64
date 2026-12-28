// Measures how many files per second a scan reads and puts in the index.
//
//   scan_benchmark [<number of files>] [<bytes in each file>]

#include <chrono>
#include <cstdio>
#include <string>

#include "core/index/lsm_index.h"
#include "core/scan/scanner.h"
#include "tests/support/test_support.h"

int main(int argc, char** argv) {
    const int files = argc > 1 ? std::stoi(argv[1]) : 20000;
    const int bytes = argc > 2 ? std::stoi(argv[2]) : 4096;

    test_support::TemporaryFolder folder;
    for (int i = 0; i < files; ++i) {
        const auto subfolder = folder.path() / std::to_string(i / 100);
        test_support::writeFile(subfolder / (std::to_string(i) + ".bin"), std::string(bytes, static_cast<char>(i)));
    }

    LSMIndex index((folder.path() / "index").string());
    int found = 0;
    ScanOptions options;
    options.computeHeadTail = true;

    const auto start = std::chrono::steady_clock::now();
    Scanner().scanVolume(folder.path().string(), options, [&](const ScanEvent& event) {
        if (event.type == ScanEventType::FileAdded) {
            index.put(event.fileEntry);
            ++found;
        }
    });
    const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;

    std::printf("%d files of %d bytes in %.3f s: %.0f files per second\n", found, bytes, time.count(),
                found / time.count());
    return found == files ? 0 : 1;
}
