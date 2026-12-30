#include "tabs/dashboard/system_info.h"

#include <QFile>
#include <QList>
#include <QSysInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#ifdef Q_OS_LINUX
// The files of /proc say that their size is 0, so they are read until their end
static QByteArray readAll(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
#endif

static quint64 kilobytesOf(const QByteArray& line) {
    // MemTotal:       16270820 kB
    return line.simplified().split(' ').value(1).toULongLong() * 1024;
}

MemoryInfo readMemoryInfo(const QByteArray& meminfo) {
    MemoryInfo info;
    for (const QByteArray& line : meminfo.split('\n')) {
        if (line.startsWith("MemTotal:"))
            info.total = kilobytesOf(line);
        else if (line.startsWith("MemAvailable:"))
            info.available = kilobytesOf(line);
    }
    return info;
}

MemoryInfo memoryInfo() {
#if defined(Q_OS_LINUX)
    return readMemoryInfo(readAll("/proc/meminfo"));
#elif defined(Q_OS_WIN)
    MEMORYSTATUSEX status = {};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    return {status.ullAvailPhys, status.ullTotalPhys};
#else
    return {};
#endif
}

QString processorName() {
#ifdef Q_OS_LINUX
    for (const QByteArray& line : readAll("/proc/cpuinfo").split('\n')) {
        if (line.startsWith("model name"))
            return QString::fromUtf8(line.mid(line.indexOf(':') + 1).trimmed());
    }
#endif
    return QSysInfo::currentCpuArchitecture();
}
