#include "startup.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QLocale>

namespace {
QString selectLanguage(const QStringList &preferences)
{
    bool sawChinese = false;
    for (const auto &preference : preferences) {
        const auto tag = preference.trimmed().replace('_', '-').section('.', 0, 0).section('@', 0, 0);
        const QLocale locale(tag);
        if (locale.language() == QLocale::English)
            break;
        if (locale.language() != QLocale::Chinese)
            continue;

        // Qt may append a bare "zh" after zh-Hant. It does not imply a preference for Hans.
        if (sawChinese && tag.compare("zh", Qt::CaseInsensitive) == 0)
            continue;
        sawChinese = true;
        const auto script = tag.section('-', 1, 1);
        const bool simplified = script.size() == 4 ? script.compare("Hans", Qt::CaseInsensitive) == 0
                                                   : locale.script() == QLocale::SimplifiedHanScript;
        if (simplified)
            return QStringLiteral("zh_CN");
    }
    return QStringLiteral("en");
}
}

StartupOptions parseStartupOptions(const QStringList &arguments, const QStringList &uiLanguages)
{
    QCommandLineParser parser;
    const QCommandLineOption lang("lang", {}, "locale");
    parser.addOption(lang);
    if (!parser.parse(arguments))
        return {{}, {}, parser.errorText()};

    // An explicit locale replaces the entire system list, even when unsupported.
    const auto preferences = parser.isSet(lang) ? QStringList{parser.value(lang)} : uiLanguages;
    return {selectLanguage(preferences), parser.positionalArguments().value(0), {}};
}

UiTranslations::UiTranslations(const QString &language)
{
    if (language == "en" || !m_viewer.load(":/i18n/alcor_" + language + ".qm") || m_viewer.isEmpty())
        return;
    if (m_base.load(":/i18n/qtbase_" + language + ".qm"))
        QCoreApplication::installTranslator(&m_base);
    if (m_multimedia.load(":/i18n/qtmultimedia_" + language + ".qm"))
        QCoreApplication::installTranslator(&m_multimedia);
    QCoreApplication::installTranslator(&m_viewer);
    m_language = language;
}
