#include "tabs/trends/scan_history.h"

#include <mutex>
#include <optional>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

// Nothing if there is a file and it cannot be understood
static std::optional<QJsonArray> read(const std::filesystem::path& path) {
    QFile file(path);
    if (!file.exists())
        return QJsonArray();
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    return document.isArray() ? std::optional(document.array()) : std::nullopt;
}

std::vector<ScanPoint> lastFolderHistory(const std::filesystem::path& file) {
    const QJsonArray scans = read(file).value_or(QJsonArray());
    std::vector<ScanPoint> points;
    for (const QJsonValue& value : scans) {
        // The oldest ones have no folder, because they added up everything that had been scanned
        const QString folder = value["folder"].toString();
        if (!folder.isEmpty())
            points.push_back({folder, QDateTime::fromString(value["ts"].toString(), Qt::ISODate),
                              static_cast<quint64>(value["total"].toInteger())});
    }
    if (points.empty())
        return {};
    std::erase_if(points, [last = points.back().folder](const ScanPoint& point) { return point.folder != last; });
    return points;
}

bool addToHistory(const std::filesystem::path& file, const ScanSummary& summary) {
    // Two tasks at once would read the same scans, and the last one to write would lose the other one's
    static std::mutex mutex;
    const std::lock_guard lock(mutex);

    std::optional<QJsonArray> scans = read(file);
    if (!scans)
        return false;
    scans->append(QJsonObject{{"folder", summary.folder},
                              {"ts", summary.ended.toString(Qt::ISODate)},
                              {"total", static_cast<qint64>(summary.bytes)}});

    std::error_code problem;
    std::filesystem::create_directories(file.parent_path(), problem);
    QSaveFile saved(QString::fromStdString(file.string()));
    // commit() fails if the write has failed
    if (!saved.open(QIODevice::WriteOnly))
        return false;
    saved.write(QJsonDocument(*scans).toJson());
    return saved.commit();
}
