#include "services/scan_text.h"

#include <QCoreApplication>
#include <QLocale>

#include "modules/frontend/text.h"

using modules::frontend::printable;
using modules::frontend::sizeText;

struct ScanText {
    Q_DECLARE_TR_FUNCTIONS(ScanText)
};

QString amountText(quint64 files, quint64 bytes) {
    const QString size = sizeText(bytes);
    return files == 1 ? ScanText::tr("1 file, %1").arg(size)
                      : ScanText::tr("%1 files, %2").arg(QLocale().toString(files), size);
}

QString progressText(ScanService::State state, quint64 files, quint64 bytes) {
    return state == ScanService::State::Cancelling ? ScanText::tr("Cancelling the scan...")
                                                   : ScanText::tr("Scanning: %1").arg(amountText(files, bytes));
}

QString outcomeText(ScanSummary::Outcome outcome) {
    switch (outcome) {
    case ScanSummary::Outcome::Finished:
        return ScanText::tr("Finished");
    case ScanSummary::Outcome::Incomplete:
        return ScanText::tr("Incomplete");
    case ScanSummary::Outcome::Cancelled:
        return ScanText::tr("Cancelled");
    case ScanSummary::Outcome::Failed:
        return ScanText::tr("Failed");
    }
    return {};
}

QString summaryText(const ScanSummary& summary) {
    const QString folder = printable(summary.folder);
    if (summary.outcome == ScanSummary::Outcome::Failed)
        return ScanText::tr("%1 could not be scanned: %2").arg(folder, printable(summary.error));
    const QString text = summary.filtered ? ScanText::tr("%1: %2 in %3, without what the settings leave out")
                                          : ScanText::tr("%1: %2 in %3");
    return text.arg(outcomeText(summary.outcome), amountText(summary.files, summary.bytes), folder);
}
