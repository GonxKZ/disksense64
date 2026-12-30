#ifndef SERVICES_LAST_RESULT_H
#define SERVICES_LAST_RESULT_H

#include <optional>

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>

class LSMIndex;

// How a scan has ended
struct ScanSummary {
    enum class Outcome {
        Finished,
        Incomplete, // Something inside the folder could not be read. The scanner does not say it yet
        Cancelled,
        Failed, // The folder could not be opened
    };

    QString folder;
    QString requester; // The tab that asked for it
    Outcome outcome = Outcome::Finished;
    quint64 files = 0;
    quint64 bytes = 0;
    bool filtered = false; // The settings may have left out some files, which are not in these figures
    QDateTime ended;
    QString error;      // Why it has failed. Empty if it has not
    QStringList unread; // What could not be read, each with its reason. The scanner does not say it yet
};

// What the tabs show of the scans. They can read it, but only the scan service changes it.
class LastResult : public QObject {
    Q_OBJECT

public:
    explicit LastResult(const LSMIndex& index, QObject* parent = nullptr);

    // Empty until a scan ends
    const std::optional<ScanSummary>& summary() const { return m_summary; }

    // Every file that the window knows of, from this scan and from the others. It can be read from any thread, and it
    // has to be read from a background task: with many files it takes longer than the window can wait.
    const LSMIndex& index() const { return m_index; }

signals:
    // A scan has ended or the index has changed
    void changed();

private:
    friend class ScanService;

    const LSMIndex& m_index;
    std::optional<ScanSummary> m_summary;
};

#endif // SERVICES_LAST_RESULT_H
