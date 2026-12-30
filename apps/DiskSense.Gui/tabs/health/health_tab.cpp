#include "tabs/health/health_tab.h"

#include <algorithm>
#include <array>

#include <QPushButton>
#include <QVBoxLayout>

#include "modules/frontend/widgets/progress_row.h"
#include "services/follow_task.h"
#include "services/run_program.h"
#include "services/services.h"
#include "window/registry.h"

HealthTab::HealthTab(Services& services)
    : m_services(services)
    , m_read(new QPushButton(tr("&Scan Disks (SMART)")))
    , m_results(new ResultsDisplay()) {
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_read);
    layout->addWidget(m_results, 1);
    connect(m_read, &QPushButton::clicked, this, &HealthTab::read);
}

static QStringList readDisk(const QString& disk, TaskControl& control) {
    static const std::array wanted = {"Model",          "Serial",     "SMART overall-health", "Reallocated_Sector_Ct",
                                      "Power_On_Hours", "Temperature"};
    const ProgramResult result = runProgram("smartctl", {"-i", "-H", "-A", disk}, control);
    const QStringList output = QString::fromLocal8Bit(result.output).split('\n', Qt::SkipEmptyParts);

    QStringList lines = {HealthTab::tr("Device: %1").arg(disk)};
    for (const QString& line : output) {
        if (std::any_of(wanted.begin(), wanted.end(), [&line](const char* word) { return line.contains(word); }))
            lines << "  " + line.trimmed();
    }
    // Without any of them, its last line says why: that it needs more permissions, for example
    if (lines.size() == 1 && !output.isEmpty())
        lines << "  " + output.last().trimmed();
    return lines;
}

static QStringList readDisks(TaskControl& control) {
    const ProgramResult scan = runProgram("smartctl", {"--scan"}, control);
    if (scan.exitCode != 0)
        return {HealthTab::tr("smartctl could not be run: %1").arg(scan.error)};

    QStringList disks;
    for (const QString& line : QString::fromLocal8Bit(scan.output).split('\n')) {
        if (line.startsWith("/dev/"))
            disks << line.section(' ', 0, 0);
    }
    QStringList lines;
    for (const QString& disk : disks) {
        control.report(disks.indexOf(disk), disks.size());
        if (!control.cancelled())
            lines << readDisk(disk, control);
    }
    return disks.isEmpty() ? QStringList{HealthTab::tr("smartctl has not found any disk.")} : lines;
}

void HealthTab::read() {
    m_results->clear();
    Task* task =
        m_services.tasks.run(this, readDisks, [this](const QStringList& lines) { m_results->addMessages(lines); });
    followTask(task, m_results->progress(), m_read, tr("Reading the disks..."));
}

static QString title() { return HealthTab::tr("Disk Health"); }

static QWidget* create(Services& services, WindowFrame&) { return new HealthTab(services); }

static const Registered<TabEntry> registered({"health", 60, title, create});
