#include "startup.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QLocale>

namespace {
QString selectLanguage(const QStringList& preferences) {
    for(const auto& preference : preferences) {
        const auto tag = preference.trimmed().replace('_', '-').section('.', 0, 0).section('@', 0, 0);
        const QLocale locale(tag);
        switch(locale.language()) {
            case QLocale::Chinese: {
                const auto script = locale.script();
                const auto territory = locale.territory();
                if(script == QLocale::TraditionalHanScript || territory == QLocale::Taiwan || territory == QLocale::HongKong)
                    return QStringLiteral("zh_TW");
                return QStringLiteral("zh_CN");
            }
            case QLocale::English:
                return QStringLiteral("en");
            case QLocale::Japanese:
                return QStringLiteral("ja");
            default:
                continue;
        }
    }
    return QStringLiteral("en");
}

}  // namespace

StartupOptions parseStartupOptions(const QStringList& arguments, const QStringList& uiLanguages) {
    QCommandLineParser parser;
    const QCommandLineOption lang("lang", {}, "locale");
    parser.addOption(lang);
    if(!parser.parse(arguments)) return {{}, {}, parser.errorText()};

    // An explicit locale replaces the entire system list, even when unsupported.
    const auto preferences = parser.isSet(lang) ? QStringList{parser.value(lang)} : uiLanguages;
    return {selectLanguage(preferences), parser.positionalArguments().value(0), {}};
}

UiTranslations::UiTranslations(const QString& language) {
    if(language == "en" || !m_viewer.load(":/i18n/alcor_" + language + ".qm") || m_viewer.isEmpty()) return;
    if(m_base.load(":/i18n/qtbase_" + language + ".qm")) QCoreApplication::installTranslator(&m_base);
    if(m_multimedia.load(":/i18n/qtmultimedia_" + language + ".qm")) QCoreApplication::installTranslator(&m_multimedia);
    QCoreApplication::installTranslator(&m_viewer);
    m_language = language;
}
