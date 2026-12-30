#ifndef PLATFORM_I18N_H
#define PLATFORM_I18N_H

#include <memory>
#include <vector>

#include <QList>
#include <QString>
#include <QTranslator>

// The language of the window. Its texts are written in English, and each folder of the program brings its own
// catalogue for every other language: <folder>_es.ts for Spanish.
class I18nManager {
public:
    struct LanguageInfo {
        QString code; // Such as "es"
        QString name; // In the language itself, because whoever looks for it may not know another one
    };

    I18nManager() = default;
    // The texts go back to English
    ~I18nManager();

    // English and those that have a catalogue in this program
    static QList<LanguageInfo> availableLanguages();

    // From now on, tr() and QLocale() use this language. If there is no catalogue for it, they use English and it
    // returns false.
    bool loadLanguage(const QString& code);

    QString currentLanguage() const { return m_language; }

private:
    Q_DISABLE_COPY(I18nManager)

    QString m_language = "en";
    std::vector<std::unique_ptr<QTranslator>> m_translators;
};

#endif // PLATFORM_I18N_H
