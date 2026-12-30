#ifndef SERVICES_SCAN_TEXT_H
#define SERVICES_SCAN_TEXT_H

#include <QString>

#include "services/last_result.h"
#include "services/scan_service.h"

// The same words for a scan in all the window

// Such as "1,204 files, 3.5 MB"
QString amountText(quint64 files, quint64 bytes);

// Such as "Scanning: 1,204 files, 3.5 MB". If the scan is being cancelled, it only says that
QString progressText(ScanService::State state, quint64 files, quint64 bytes);

// Such as "Cancelled"
QString outcomeText(ScanSummary::Outcome outcome);

// Such as "Finished: 1,204 files, 3.5 MB in /data". If the settings may have left files out, it says so
QString summaryText(const ScanSummary& summary);

#endif // SERVICES_SCAN_TEXT_H
