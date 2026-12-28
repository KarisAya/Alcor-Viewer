#include "manifest.h"

#include <QCoreApplication>
#include <QRegularExpression>

namespace Plugins
{
std::optional<Manifest> Manifest::parse(const QJsonObject &data, const QString &uiLanguage, QString &error)
{
    static const QRegularExpression identifier(R"(^[a-zA-Z][a-zA-Z0-9_-]*(\.[a-zA-Z0-9_-]+)+$)");
    error.clear();
    Manifest manifest;
    manifest.id = data.value("id").toString();
    manifest.version = data.value("version").toString().trimmed();
    const auto name = data.value("name");
    const auto names = name.toObject();
    manifest.name = (name.isObject() ? names.value("en") : name).toString().trimmed();
    if (!identifier.match(manifest.id).hasMatch() || manifest.name.isEmpty() || manifest.version.isEmpty()) {
        error = QCoreApplication::translate("PluginManifest", "Invalid plugin id, name, or version.");
        return {};
    }
    const auto localized = names.value(uiLanguage).toString().trimmed();
    if (!localized.isEmpty())
        manifest.name = localized;
    const auto settings = data.value("hasSettings");
    if (!settings.isUndefined() && !settings.isBool()) {
        error = QCoreApplication::translate("PluginManifest", "hasSettings must be a boolean.");
        return {};
    }
    manifest.hasSettings = settings.toBool();
    return manifest;
}
} // namespace Plugins
