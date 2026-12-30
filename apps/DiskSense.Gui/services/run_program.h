#ifndef SERVICES_RUN_PROGRAM_H
#define SERVICES_RUN_PROGRAM_H

#include <QByteArray>
#include <QString>
#include <QStringList>

#include "services/background_tasks.h"

struct ProgramResult {
    int exitCode = 0;
    QByteArray output;
    QString error; // What the program has written as an error, or why it could not run. Empty if there is none
};

// Runs another program and waits for it, so call it from a background task. If the task is cancelled, the program is
// stopped.
ProgramResult runProgram(const QString& program, const QStringList& arguments, TaskControl& control);

#endif // SERVICES_RUN_PROGRAM_H
