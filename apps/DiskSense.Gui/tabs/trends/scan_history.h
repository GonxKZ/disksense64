#ifndef TRENDS_SCAN_HISTORY_H
#define TRENDS_SCAN_HISTORY_H

#include <filesystem>
#include <vector>

#include <QDateTime>
#include <QString>

#include "services/last_result.h"

// How much each finished scan has found, saved in a file. Both functions read the disk.

struct ScanPoint {
    QString folder;
    QDateTime ended;
    quint64 bytes = 0;
};

// The scans of the folder that was scanned the last, from the oldest to the newest
std::vector<ScanPoint> lastFolderHistory(const std::filesystem::path& file);

// Returns false if it could not be saved, or if what the file has cannot be read. The file is then as it was
bool addToHistory(const std::filesystem::path& file, const ScanSummary& summary);

#endif // TRENDS_SCAN_HISTORY_H
