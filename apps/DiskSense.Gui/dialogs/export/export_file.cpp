#include "dialogs/export/export_file.h"

#include <stdexcept>

#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

static QByteArray toJson(const FileEntry& file) {
    const QJsonObject object = {{"path", QString::fromStdString(file.fullPath)},
                                {"size", static_cast<qint64>(file.sizeLogical)}};
    return "  " + QJsonDocument(object).toJson(QJsonDocument::Compact);
}

static QByteArray toCsv(const FileEntry& file) {
    const QByteArray path = QString::fromStdString(file.fullPath).toUtf8().replace('"', "\"\"");
    return '"' + path + "\"," + QByteArray::number(quint64(file.sizeLogical)) + '\n';
}

void exportFiles(const std::vector<FileEntry>& files, const QString& destination, TaskControl& control) {
    const bool json = destination.endsWith(".json", Qt::CaseInsensitive);
    QSaveFile output(destination);
    if (!output.open(QIODevice::WriteOnly))
        throw std::runtime_error(output.errorString().toStdString());

    output.write(json ? "[\n" : "path,size\n");
    qint64 written = 0;
    for (const FileEntry& file : files) {
        if (control.cancelled())
            return;
        control.report(++written, static_cast<qint64>(files.size()));
        if (json)
            output.write(toJson(file) + (written < static_cast<qint64>(files.size()) ? ",\n" : "\n"));
        else
            output.write(toCsv(file));
    }
    if (json)
        output.write("]\n");
    // It fails if any of the writes above has failed
    if (!output.commit())
        throw std::runtime_error(output.errorString().toStdString());
}
