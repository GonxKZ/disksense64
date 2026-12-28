#include <atomic>
#include <cassert>

#include "core/scan/win_mft.h"

// Reading the NTFS table needs Windows and administrator rights. Without them it has to say so and report no file,
// because the scanner goes back to walking the folders only when it returns false.
int main() {
#ifdef _WIN32
    const char* volume = "C:\\";
#else
    const char* volume = "/";
#endif
    std::atomic<int> count{0};
    const bool read = winfs::enumerate_mft(volume, [&](const ScanEvent& event) {
        if (event.type == ScanEventType::FileAdded)
            count++;
    });
#ifndef _WIN32
    assert(!read);
#endif
    assert(read == (count.load() > 0));
    return 0;
}
