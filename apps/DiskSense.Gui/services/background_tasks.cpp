#include "services/background_tasks.h"

#include <algorithm>
#include <exception>

#include <QThread>

Task::Task(std::function<void()> show, QObject* parent)
    : QObject(parent)
    , m_show(std::move(show)) {
    m_clock.setInterval(100);
    connect(&m_clock, &QTimer::timeout, this, [this] { emit progressed(m_control->m_done, m_control->m_total); });
    m_clock.start();
}

void Task::end(const QString& error) {
    m_clock.stop();
    const Outcome outcome = m_control->m_cancelled ? Outcome::Cancelled
                            : error.isEmpty()      ? Outcome::Done
                                                   : Outcome::Failed;
    if (outcome == Outcome::Done)
        m_show();
    emit ended(outcome, outcome == Outcome::Failed ? error : QString());
    deleteLater();
}

BackgroundTasks::BackgroundTasks(QObject* parent)
    : QObject(parent) {
    // Most of them wait for the disk or for another program, so there can be more of them than processors
    m_threads.setMaxThreadCount(std::max(16, QThread::idealThreadCount()));
}

BackgroundTasks::~BackgroundTasks() {
    for (Task* task : findChildren<Task*>())
        task->cancel();
    m_threads.waitForDone();
}

Task* BackgroundTasks::start(QObject* owner, std::function<void(TaskControl&)> work, std::function<void()> show) {
    auto* task = new Task(std::move(show), this);
    connect(owner, &QObject::destroyed, task, &Task::cancel);
    m_threads.start([task, control = task->m_control, work = std::move(work)] {
        QString error;
        try {
            if (!control->cancelled())
                work(*control);
        } catch (const std::exception& exception) {
            error = QString::fromLocal8Bit(exception.what());
        }
        QMetaObject::invokeMethod(task, [task, error] { task->end(error); }, Qt::QueuedConnection);
    });
    return task;
}
