#pragma once

#include <QStringList>
#include <QTranslator>

struct StartupOptions {
    QString language;
    QString file;
    QString error;
};

StartupOptions parseStartupOptions(const QStringList& arguments, const QStringList& uiLanguages);

// Construct before any windows or plugins and keep alive for the whole event loop.
class UiTranslations final {
public:
    explicit UiTranslations(const QString& language);
    QString language() const {
        return m_language;
    }

private:
    QString m_language = QStringLiteral("en");
    QTranslator m_base;
    QTranslator m_multimedia;
    QTranslator m_viewer;
};
