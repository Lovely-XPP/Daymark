#include "language.h"

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QLibraryInfo>
#include <QSettings>

Language::Language(const QString &directory, const QLocale &system)
    : m_system(system)
{
    if (!m_english.load(":/i18n/daymark_en.qm"))
        qWarning("Daymark English translation is missing");
    (void)m_qtChinese.load("qtbase_zh_CN", QLibraryInfo::path(QLibraryInfo::TranslationsPath));

    loadPreferences(directory);
    QCoreApplication::instance()->installEventFilter(this);
}

void Language::loadPreferences(const QString &directory)
{
    const bool initial = m_settingsFile.isEmpty();
    m_settingsFile = QDir(directory).filePath("desktop.ini");
    const auto saved = QSettings(m_settingsFile, QSettings::IniFormat).value("language").toString();
    m_preference = saved == "en" || saved == "zh_CN" ? saved : QString{};
    const bool useEnglish = resolveEnglish(m_preference) && !m_english.isEmpty();
    if (initial || useEnglish != english()) apply(useEnglish);
    emit preferenceChanged();
}

bool Language::resolveEnglish(const QString &preference) const
{
    if (!preference.isEmpty()) return preference == "en";
    // The preferred display language can differ from regional date/number settings.
    const auto languages = m_system.uiLanguages();
    const auto first = languages.isEmpty() ? m_system.language() : QLocale::codeToLanguage(languages.first().section('-', 0, 0));
    return first != QLocale::Chinese && first != QLocale::Cantonese;
}

bool Language::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::LocaleChange && watched == QCoreApplication::instance() && followsSystem()) {
        const bool useEnglish = resolveEnglish({}) && !m_english.isEmpty();
        if (useEnglish != english()) apply(useEnglish);
    }
    return false;
}

bool Language::select(bool useEnglish)
{
    return savePreference(useEnglish ? "en" : "zh_CN");
}

bool Language::followSystem()
{
    return savePreference({});
}

bool Language::savePreference(const QString &preference)
{
    if (preference == m_preference) return true;
    const bool useEnglish = resolveEnglish(preference);
    if (useEnglish && m_english.isEmpty()) return false;
    // Pinning the current system language is also an explicit choice.
    QSettings settings(m_settingsFile, QSettings::IniFormat);
    if (preference.isEmpty()) settings.remove("language");
    else settings.setValue("language", preference);
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    m_preference = preference;
    if (useEnglish != english()) apply(useEnglish);
    emit preferenceChanged();
    return true;
}

void Language::apply(bool useEnglish)
{
    const bool switched = s_english != useEnglish;
    s_english = useEnglish;
    QCoreApplication::removeTranslator(useEnglish ? &m_qtChinese : &m_english);
    auto *translator = useEnglish ? &m_english : &m_qtChinese;
    if (!translator->isEmpty()) QCoreApplication::installTranslator(translator);
    if (switched) emit changed();
}
