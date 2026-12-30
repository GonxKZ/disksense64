#include "services/run_program.h"

#include <QProcess>

ProgramResult runProgram(const QString& program, const QStringList& arguments, TaskControl& control) {
    QProcess process;
    // Without a keyboard, a program that asks for something fails instead of waiting for an answer
    process.setStandardInputFile(QProcess::nullDevice());
    process.start(program, arguments);
    while (process.state() != QProcess::NotRunning && !process.waitForFinished(100)) {
        if (control.cancelled())
            process.kill();
    }

    ProgramResult result;
    result.output = process.readAllStandardOutput();
    result.error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
    if (process.error() == QProcess::FailedToStart || process.exitStatus() == QProcess::CrashExit) {
        result.exitCode = -1;
        result.error = process.errorString();
    } else {
        result.exitCode = process.exitCode();
    }
    return result;
}
