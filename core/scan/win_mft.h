#ifndef CORE_SCAN_WIN_MFT_H
#define CORE_SCAN_WIN_MFT_H

#include <functional>
#include <string>
#include "core/scan/scanner.h"

namespace winfs {

// Enumerate NTFS Master File Table and invoke callback for each file entry.
// Returns false if not supported or on error.
bool enumerate_mft(const std::string& volumePath, std::function<void(const ScanEvent&)> cb);

} // namespace winfs

#endif // CORE_SCAN_WIN_MFT_H
