#ifndef DASHBOARD_SYSTEM_INFO_H
#define DASHBOARD_SYSTEM_INFO_H

#include <QByteArray>
#include <QString>

struct MemoryInfo {
    quint64 available = 0;
    quint64 total = 0;
};

// The two numbers of /proc/meminfo, in bytes. What Linux keeps in memory only to go faster counts as available,
// because it gives it back as soon as a program asks for it.
MemoryInfo readMemoryInfo(const QByteArray& meminfo);

// About this computer. The memory is all 0 if the system does not tell
MemoryInfo memoryInfo();
QString processorName();

#endif // DASHBOARD_SYSTEM_INFO_H
