#include <doctest/doctest.h>

#include "services/scan_text.h"

static ScanSummary summaryOf(ScanSummary::Outcome outcome, quint64 files) {
    ScanSummary summary;
    summary.folder = "/data/<b>\n";
    summary.outcome = outcome;
    summary.files = files;
    summary.bytes = 3 << 20;
    return summary;
}

TEST_CASE("a scan says how it has ended, with how many files and in which folder") {
    using Outcome = ScanSummary::Outcome;

    CHECK(summaryText(summaryOf(Outcome::Finished, 1204)).toStdString() ==
          "Finished: 1,204 files, 3.0 MB in /data/<b>?");
    CHECK(summaryText(summaryOf(Outcome::Incomplete, 1)).toStdString() == "Incomplete: 1 file, 3.0 MB in /data/<b>?");
    CHECK(summaryText(summaryOf(Outcome::Cancelled, 0)).toStdString() == "Cancelled: 0 files, 3.0 MB in /data/<b>?");
}

TEST_CASE("the figures of a scan say that the settings may have left files out of them") {
    ScanSummary summary = summaryOf(ScanSummary::Outcome::Finished, 0);
    summary.filtered = true;

    CHECK(summaryText(summary).toStdString() ==
          "Finished: 0 files, 3.0 MB in /data/<b>?, without what the settings leave out");
}

TEST_CASE("a scan that fails has no figures") {
    ScanSummary summary = summaryOf(ScanSummary::Outcome::Failed, 0);
    summary.filtered = true;
    summary.error = "Permission denied";

    CHECK(summaryText(summary).toStdString() == "/data/<b>? could not be scanned: Permission denied");
}

TEST_CASE("a scan that is being cancelled only says that") {
    CHECK(progressText(ScanService::State::Scanning, 2, 3 << 20).toStdString() == "Scanning: 2 files, 3.0 MB");
    CHECK(progressText(ScanService::State::Cancelling, 2, 3 << 20).toStdString() == "Cancelling the scan...");
}

TEST_CASE("the names of the files cannot change the text around them") {
    ScanSummary summary = summaryOf(ScanSummary::Outcome::Finished, 2);
    summary.folder = "/data/%1 %2 %3";

    CHECK(summaryText(summary).toStdString() == "Finished: 2 files, 3.0 MB in /data/%1 %2 %3");
}
