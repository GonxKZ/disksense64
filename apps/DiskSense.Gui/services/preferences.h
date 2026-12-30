#ifndef SERVICES_PREFERENCES_H
#define SERVICES_PREFERENCES_H

#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QVariant>

// The files that a scan takes in
struct ScanFilters {
    QStringList excludedFolders; // With their whole path
    QStringList fileTypes;       // Such as ".jpg", in lower case. None means every type
    quint64 minFileSize = 0;     // In bytes
    quint64 maxFileSize = 0;     // In bytes. 0 means that there is no limit
};

// What the person has chosen. Nothing else in the window reads or writes the file of settings.
class Preferences : public QObject {
    Q_OBJECT

public:
    explicit Preferences(const QString& file, QObject* parent = nullptr);

    ScanFilters scanFilters() const;
    void setScanFilters(const ScanFilters& filters);

    // Where the dialogs that ask for a folder begin. It is the home of the person until they choose another one
    QString startFolder() const;
    void setStartFolder(const QString& folder);

    // A code such as "es". It is the language of the system until the person chooses another one
    QString language() const;
    void setLanguage(const QString& code);

    bool showsWelcome() const;
    void setShowsWelcome(bool shows);

    // What only one tab or dialog has to remember, under a key that begins with its name: "automation/tasks"
    QVariant value(const QString& key, const QVariant& otherwise = {}) const;
    void setValue(const QString& key, const QVariant& value);

    // ".jpg" from "jpg", "*.jpg" or ".JPG". Empty if the text is not a type of file
    static QString fileType(const QString& text);

signals:
    // Whoever uses a preference reads it again
    void changed();

private:
    bool store(const QString& key, const QVariant& value);

    QSettings m_settings;
};

#endif // SERVICES_PREFERENCES_H
