#ifndef VISUALIZATION_FOLDER_CHARTS_H
#define VISUALIZATION_FOLDER_CHARTS_H

#include <memory>
#include <vector>

#include <QDate>
#include <QString>

#include "core/gfx/charts.h"
#include "core/gfx/treemap.h"
#include "core/index/lsm_index.h"
#include "services/background_tasks.h"

// The data of the charts. All of it takes long with many files, so call it from a background task.

struct FoundFile {
    QString name;
    quint64 size = 0;
    QDate changed;
};

// Every file inside the folder, or only some of them if it is cancelled. If the folder cannot be opened, it throws
std::vector<FoundFile> readFolder(const QString& folder, TaskControl& control);

// How much the files of each type take up. Only those whose name contains the filter count
ChartData sizeByType(const std::vector<FoundFile>& files, const QString& filter);

// How much take up the files that changed in each of the last 12 months. The first one has the older ones too
ChartData sizeByMonth(const std::vector<FoundFile>& files, const QString& filter, const QDate& today);

// A map of the largest files of the index that are inside the folder
std::unique_ptr<TreemapNode> mapOf(const LSMIndex& index, const QString& folder);

#endif // VISUALIZATION_FOLDER_CHARTS_H
