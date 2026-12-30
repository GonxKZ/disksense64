#include "platform/i18n.h"

#include <algorithm>

#include <QCoreApplication>
#include <QDir>
#include <QLocale>
#include <QMap>

static const char* const catalogues = ":/translations";

I18nManager::~I18nManager() { loadLanguage("en"); }

QList<I18nManager::LanguageInfo> I18nManager::availableLanguages() {
    QMap<QString, LanguageInfo> languages = {{"en", {"en", "English"}}};
    for (const QString& file : QDir(catalogues).entryList({"*_*.qm"})) {
        const QString code = file.section('_', -1).section('.', 0, 0);
        // Some have the country too, as in "español de España"
        QString name = QLocale(code).nativeLanguageName().section(' ', 0, 0);
        name[0] = name[0].toUpper();
        languages[code] = {code, name};
    }
    return languages.values();
}

bool I18nManager::loadLanguage(const QString& code) {
    const QList<LanguageInfo> languages = availableLanguages();
    const bool found = std::any_of(languages.begin(), languages.end(),
                                   [&code](const LanguageInfo& language) { return language.code == code; });
    m_language = found ? code : "en";

    // Each one removes itself from the program
    m_translators.clear();
    const QDir folder(catalogues);
    for (const QString& file : folder.entryList({"*_" + m_language + ".qm"})) {
        auto translator = std::make_unique<QTranslator>();
        if (translator->load(folder.filePath(file)) && QCoreApplication::installTranslator(translator.get()))
            m_translators.push_back(std::move(translator));
    }

    // The numbers and the dates follow the texts. The system knows the country too, if it speaks the same language
    const QLocale chosen(m_language);
    const QLocale system = QLocale::system();
    QLocale::setDefault(system.language() == chosen.language() ? system : chosen);
    return found;
}
