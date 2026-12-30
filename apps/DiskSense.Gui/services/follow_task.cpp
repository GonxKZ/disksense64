#include "services/follow_task.h"

#include <QCoreApplication>
#include <QPushButton>

struct FollowTask {
    Q_DECLARE_TR_FUNCTIONS(FollowTask)
};

static QString outcomeText(Task::Outcome outcome, const QString& error) {
    switch (outcome) {
    case Task::Outcome::Done:
        return FollowTask::tr("Finished");
    case Task::Outcome::Cancelled:
        return FollowTask::tr("Cancelled");
    case Task::Outcome::Failed:
        return FollowTask::tr("It has failed: %1").arg(error);
    }
    return {};
}

void followTask(Task* task, ProgressRow* row, QPushButton* starter, const QString& text) {
    row->begin(text);
    starter->setEnabled(false);
    QObject::connect(row, &ProgressRow::cancelRequested, task, [task, row] {
        task->cancel();
        row->setText(FollowTask::tr("Cancelling..."));
    });
    QObject::connect(task, &Task::progressed, row, &ProgressRow::setProgress);
    QObject::connect(task, &Task::ended, row, [row, starter](Task::Outcome outcome, const QString& error) {
        starter->setEnabled(true);
        if (row->isActive())
            row->end(outcomeText(outcome, error));
    });
}
