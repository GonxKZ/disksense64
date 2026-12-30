#ifndef REMOTE_REMOTE_SCAN_H
#define REMOTE_REMOTE_SCAN_H

#include <QString>

#include "services/background_tasks.h"

struct RemoteFolder {
    quint64 files = 0;
    quint64 bytes = 0;
    QString error; // What ssh has said, if it has not been able to read the folder
};

// Counts the files of a folder of another computer. It connects with ssh, which has to be able to enter without asking
// for anything. Call it from a background task.
RemoteFolder readRemoteFolder(const QString& host, const QString& folder, TaskControl& control);

#endif // REMOTE_REMOTE_SCAN_H
