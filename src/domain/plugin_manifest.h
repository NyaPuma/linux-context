#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <optional>

struct PluginManifest final {
    // Declarative metadata only: no plugin code is loaded at this stage.
    static constexpr int supportedApiVersion = 1;
    static constexpr qint64 maxManifestBytes = 256 * 1024;

    QString id;
    QString name;
    QString version;
    QString author;
    QString license;
    int apiVersion = 0;
    QStringList capabilities;
    QString description;
    QString origin; // file path, filled during discovery

    [[nodiscard]] static QStringList knownCapabilities() {
        return {QStringLiteral("workspace.read"), QStringLiteral("workspace.write"),
                QStringLiteral("window.list"),    QStringLiteral("window.move"),
                QStringLiteral("desktop.switch"), QStringLiteral("app.launch"),
                QStringLiteral("automation.run")};
    }

    [[nodiscard]] static std::optional<PluginManifest> parse(const QByteArray& data,
                                                             QString* error = nullptr) {
        const auto fail = [error](const QString& message) -> std::optional<PluginManifest> {
            if (error) {
                *error = message;
            }
            return std::nullopt;
        };

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            return fail(QStringLiteral("JSON invalid: %1").arg(parseError.errorString()));
        }
        if (!document.isObject()) {
            return fail(QStringLiteral("The manifest must be a JSON object."));
        }

        const QJsonObject object = document.object();
        static const QStringList allowedKeys = {
            QStringLiteral("id"),           QStringLiteral("name"),
            QStringLiteral("version"),      QStringLiteral("author"),
            QStringLiteral("license"),      QStringLiteral("apiVersion"),
            QStringLiteral("capabilities"), QStringLiteral("description")};
        for (const QString& key : object.keys()) {
            if (!allowedKeys.contains(key)) {
                return fail(QStringLiteral("Unknown top-level key: %1").arg(key));
            }
        }

        const auto required = [&object](const char* key, QString& target) {
            const QJsonValue value = object.value(QLatin1String(key));
            if (!value.isString() || value.toString().trimmed().isEmpty()) {
                return false;
            }
            target = value.toString().trimmed();
            return true;
        };

        PluginManifest manifest;
        if (!required("id", manifest.id)) {
            return fail(QStringLiteral("Required identifier is missing."));
        }
        // Reverse-DNS: at least two labels, starting with a letter, no spaces and no path.
        static const QRegularExpression idPattern(
            QStringLiteral("^[A-Za-z][A-Za-z0-9_-]*(\\.[A-Za-z][A-Za-z0-9_-]*)+\\z"));
        if (manifest.id.length() > 255 || !idPattern.match(manifest.id).hasMatch()) {
            return fail(QStringLiteral("Invalid reverse-DNS identifier: %1").arg(manifest.id));
        }
        if (!required("name", manifest.name) || !required("version", manifest.version) ||
            !required("author", manifest.author) || !required("license", manifest.license)) {
            return fail(QStringLiteral("Required fields missing: name, version, author, license."));
        }

        const QJsonValue apiValue = object.value(QStringLiteral("apiVersion"));
        if (!apiValue.isDouble() ||
            apiValue.toDouble() != static_cast<double>(supportedApiVersion)) {
            return fail(
                QStringLiteral("Incompatible apiVersion; supported: %1").arg(supportedApiVersion));
        }
        manifest.apiVersion = apiValue.toInt();

        const QJsonValue capabilitiesValue = object.value(QStringLiteral("capabilities"));
        if (!capabilitiesValue.isArray()) {
            return fail(QStringLiteral("Capabilities must be a list."));
        }
        const QStringList known = knownCapabilities();
        for (const QJsonValue& capability : capabilitiesValue.toArray()) {
            if (!capability.isString() || !known.contains(capability.toString())) {
                return fail(QStringLiteral("Unknown capability: %1")
                                .arg(capability.isString() ? capability.toString()
                                                           : QStringLiteral("<invalid>")));
            }
            manifest.capabilities.append(capability.toString());
        }

        const QJsonValue descriptionValue = object.value(QStringLiteral("description"));
        if (descriptionValue.isString()) {
            manifest.description = descriptionValue.toString().trimmed();
        }
        return manifest;
    }
};
