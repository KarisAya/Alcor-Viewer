#pragma once

#include <QJsonObject>
#include <optional>

namespace Plugins {
// Everything needed to present a plugin without instantiating it.
struct Manifest {
    QString id;
    QString name;
    QString version;
    bool hasSettings = false;

    static std::optional<Manifest> parse(const QJsonObject& data, const QString& uiLanguage, QString& error);
};
}  // namespace Plugins
