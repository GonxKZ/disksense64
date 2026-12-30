#ifndef EXPORT_EXPORT_FILE_H
#define EXPORT_EXPORT_FILE_H

#include <vector>

#include <QString>

#include "core/model/model.h"
#include "services/background_tasks.h"

// Writes the path and the size of each file as JSON, if the name of the destination ends in .json, or else as CSV.
// It throws std::runtime_error if it cannot write everything, and the destination is then as it was before. Call it
// from a background task.
void exportFiles(const std::vector<FileEntry>& files, const QString& destination, TaskControl& control);

#endif // EXPORT_EXPORT_FILE_H
