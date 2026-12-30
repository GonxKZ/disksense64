#ifndef SERVICES_BACKGROUND_TASKS_H
#define SERVICES_BACKGROUND_TASKS_H

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QTimer>

// What a piece of work knows of the window while it runs in its own thread
class TaskControl {
public:
    // The work asks this often, and returns as soon as it is true
    bool cancelled() const { return m_cancelled; }

    // How much is done. A total of 0 means that nobody knows how much there is
    void report(qint64 done, qint64 total = 0) {
        m_done = done;
        m_total = total;
    }

private:
    friend class Task;

    std::atomic<bool> m_cancelled = false;
    std::atomic<qint64> m_done = 0;
    std::atomic<qint64> m_total = 0;
};

// What the window knows of a piece of work. It deletes itself when the work ends, so keep it in a QPointer
class Task : public QObject {
    Q_OBJECT

public:
    enum class Outcome { Done, Cancelled, Failed };

    // Asks the work to stop. It has not stopped until ended() says so
    void cancel() { m_control->m_cancelled = true; }

signals:
    // Ten times per second at most
    void progressed(qint64 done, qint64 total);
    // Always, and only once. The error is empty unless the task has failed
    void ended(Task::Outcome outcome, const QString& error);

private:
    friend class BackgroundTasks;

    Task(std::function<void()> show, QObject* parent);
    void end(const QString& error);

    const std::shared_ptr<TaskControl> m_control = std::make_shared<TaskControl>();
    std::function<void()> m_show;
    QTimer m_clock;
};

// Does the slow work in other threads, so that the window always answers
class BackgroundTasks : public QObject {
    Q_OBJECT

public:
    explicit BackgroundTasks(QObject* parent = nullptr);
    // Cancels what is in progress and waits for it
    ~BackgroundTasks() override;

    // Runs work(control) in another thread, and then show(result) in this one.
    //
    // The work can use neither the owner nor any other widget: it receives copies of what it needs. If the task is
    // cancelled, or the owner is deleted, there is no result to show. If the work throws, the task has failed.
    template <typename Work, typename Show> Task* run(QObject* owner, Work work, Show show) {
        using Result = std::invoke_result_t<Work, TaskControl&>;
        const auto result = std::make_shared<std::optional<Result>>();
        return start(
            owner, [work = std::move(work), result](TaskControl& control) mutable { result->emplace(work(control)); },
            [show = std::move(show), result]() mutable { show(std::move(**result)); });
    }

private:
    Task* start(QObject* owner, std::function<void(TaskControl&)> work, std::function<void()> show);

    QThreadPool m_threads;
};

#endif // SERVICES_BACKGROUND_TASKS_H
