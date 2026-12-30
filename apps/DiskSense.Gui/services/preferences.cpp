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

void Preferences::setScanFilters(const ScanFilters& filters) {
    bool isNew = store(excludedFoldersKey, filters.excludedFolders);
    isNew |= store(fileTypesKey, filters.fileTypes);
    isNew |= store(minFileSizeKey, filters.minFileSize);
    isNew |= store(maxFileSizeKey, filters.maxFileSize);
    if (isNew)
        emit changed();
}

QString Preferences::startFolder() const { return value(startFolderKey, QDir::homePath()).toString(); }

void Preferences::setStartFolder(const QString& folder) { setValue(startFolderKey, folder); }

QString Preferences::language() const {
    return value(languageKey, QLocale::languageToCode(QLocale::system().language())).toString();
}

void Preferences::setLanguage(const QString& code) { setValue(languageKey, code); }

bool Preferences::showsWelcome() const { return value(showsWelcomeKey, true).toBool(); }

void Preferences::setShowsWelcome(bool shows) { setValue(showsWelcomeKey, shows); }

QVariant Preferences::value(const QString& key, const QVariant& otherwise) const {
    return m_settings.value(key, otherwise);
}

void Preferences::setValue(const QString& key, const QVariant& value) {
    if (store(key, value))
        emit changed();
}

QString Preferences::fileType(const QString& text) {
    static const QRegularExpression pattern(R"(^\*?\.?([^\s./\\*?]+)$)");
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    return match.hasMatch() ? "." + match.captured(1).toLower() : QString();
}

bool Preferences::store(const QString& key, const QVariant& value) {
    if (m_settings.contains(key) && m_settings.value(key) == value)
        return false;
    m_settings.setValue(key, value);
    return true;
}
