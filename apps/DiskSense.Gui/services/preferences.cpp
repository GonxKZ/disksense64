#include "services/preferences.h"

#include <QDir>
#include <QLocale>
#include <QRegularExpression>

// The settings that a scan ignored until now had other names. They are not read, because accepting that dialog
// without touching it saved four types of file, and a scan would have left out the rest.
static const char* const excludedFoldersKey = "scan/excludedFolders";
static const char* const fileTypesKey = "scan/fileTypes";
static const char* const minFileSizeKey = "scan/minFileSize";
static const char* const maxFileSizeKey = "scan/maxFileSize";
static const char* const startFolderKey = "ui/defaultPath";
static const char* const languageKey = "ui/language";
static const char* const showsWelcomeKey = "onboarding/showOnStartup";

Preferences::Preferences(const QString& file, QObject* parent)
    : QObject(parent)
    , m_settings(file, QSettings::NativeFormat) {}

ScanFilters Preferences::scanFilters() const {
    ScanFilters filters;
    for (const QString& folder : value(excludedFoldersKey).toStringList()) {
        if (QDir::isAbsolutePath(folder))
            filters.excludedFolders << QDir::cleanPath(folder);
    }
    for (const QString& text : value(fileTypesKey).toStringList()) {
        if (const QString type = fileType(text); !type.isEmpty())
            filters.fileTypes << type;
    }
    filters.minFileSize = value(minFileSizeKey).toULongLong();
    filters.maxFileSize = value(maxFileSizeKey).toULongLong();
    return filters;
}

bool Preferences::setScanFilters(const ScanFilters& filters) {
    return store({{excludedFoldersKey, filters.excludedFolders},
                  {fileTypesKey, filters.fileTypes},
                  {minFileSizeKey, filters.minFileSize},
                  {maxFileSizeKey, filters.maxFileSize}});
}

QString Preferences::startFolder() const { return value(startFolderKey, QDir::homePath()).toString(); }

bool Preferences::setStartFolder(const QString& folder) { return setValue(startFolderKey, folder); }

QString Preferences::language() const {
    return value(languageKey, QLocale::languageToCode(QLocale::system().language())).toString();
}

bool Preferences::setLanguage(const QString& code) { return setValue(languageKey, code); }

bool Preferences::showsWelcome() const { return value(showsWelcomeKey, true).toBool(); }

bool Preferences::setShowsWelcome(bool shows) { return setValue(showsWelcomeKey, shows); }

QVariant Preferences::value(const QString& key, const QVariant& otherwise) const {
    return m_settings.value(key, otherwise);
}

bool Preferences::setValue(const QString& key, const QVariant& value) { return store({{key, value}}); }

QString Preferences::fileType(const QString& text) {
    static const QRegularExpression pattern(R"(^\*?\.?([^\s./\\*?]+)$)");
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    return match.hasMatch() ? "." + match.captured(1).toLower() : QString();
}

// Writes the file and says whether it could. A QSettings never forgets an error, so each time it is a new one that
// writes. It has what is not written yet, because all those of the same file share it
static bool save(const QSettings& settings) {
    QSettings writer(settings.fileName(), settings.format());
    writer.sync();
    return writer.status() != QSettings::AccessError;
}

bool Preferences::store(const QVariantMap& values) {
    QVariantMap before;
    for (const auto& [key, value] : values.asKeyValueRange()) {
        if (m_settings.contains(key) && m_settings.value(key) == value)
            continue;
        before[key] = m_settings.value(key);
        m_settings.setValue(key, value);
    }
    if (before.isEmpty())
        return true;
    if (save(m_settings)) {
        emit changed();
        return true;
    }
    for (const auto& [key, value] : before.asKeyValueRange()) {
        if (value.isValid())
            m_settings.setValue(key, value);
        else
            m_settings.remove(key);
    }
    const QString problem =
        tr("The settings could not be saved in %1. Check that the disk has space and that you can write there.");
    emit notSaved(problem.arg(m_settings.fileName()));
    return false;
}
