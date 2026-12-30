#include "tabs/visualization/folder_charts.h"

#include <algorithm>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLocale>
#include <QMap>

#include "services/require_folder.h"

// More rectangles than these cannot be told apart
static const size_t filesInMap = 1000;

std::vector<FoundFile> readFolder(const QString& folder, TaskControl& control) {
    requireFolder(QDir(folder).filesystemPath());
    std::vector<FoundFile> files;
    QDirIterator it(folder, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext() && !control.cancelled()) {
        const QFileInfo file = it.nextFileInfo();
        files.push_back({file.fileName(), static_cast<quint64>(file.size()), file.lastModified().date()});
        control.report(static_cast<qint64>(files.size()));
    }
    return files;
}

static bool passes(const FoundFile& file, const QString& filter) {
    return filter.isEmpty() || file.name.contains(filter, Qt::CaseInsensitive);
}

ChartData sizeByType(const std::vector<FoundFile>& files, const QString& filter) {
    QMap<QString, double> totals;
    for (const FoundFile& file : files) {
        if (passes(file, filter))
            totals[QFileInfo(file.name).suffix().toLower()] += static_cast<double>(file.size);
    }

    ChartData data;
    for (auto it = totals.constBegin(); it != totals.constEnd(); ++it) {
        const int hue = static_cast<int>(data.count() * 360LL / totals.size());
        const QString type = it.key().isEmpty() ? QCoreApplication::translate("FolderCharts", "(none)") : it.key();
        data.addDataPoint(type, it.value(), QColor::fromHsv(hue, 200, 220));
    }
    return data;
}

ChartData sizeByMonth(const std::vector<FoundFile>& files, const QString& filter, const QDate& today) {
    std::vector<double> totals(12);
    for (const FoundFile& file : files) {
        if (!passes(file, filter))
            continue;
        const int monthsAgo = (today.year() - file.changed.year()) * 12 + today.month() - file.changed.month();
        totals[11 - std::clamp(monthsAgo, 0, 11)] += static_cast<double>(file.size);
    }

    ChartData data;
    for (int month = 0; month < 12; ++month) {
        const QString name = QLocale().standaloneMonthName(today.addMonths(month - 11).month(), QLocale::ShortFormat);
        data.addDataPoint(name, totals[month]);
    }
    return data;
}

std::unique_ptr<TreemapNode> mapOf(const LSMIndex& index, const QString& folder) {
    std::vector<FileEntry> files = index.all();
    const std::string inside = QDir::toNativeSeparators(folder.endsWith('/') ? folder : folder + '/').toStdString();
    std::erase_if(files, [&inside](const FileEntry& file) { return !file.fullPath.starts_with(inside); });

    const auto end = files.begin() + static_cast<std::ptrdiff_t>(std::min(filesInMap, files.size()));
    std::partial_sort(files.begin(), end, files.end(),
                      [](const FileEntry& a, const FileEntry& b) { return a.sizeLogical > b.sizeLogical; });
    files.erase(end, files.end());
    return TreemapLayout::createTreemap(files, Rect(0, 0, 800, 600));
}
