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
    // Apenas metadados declarativos: nenhum código de plugin é carregado nesta fase.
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
    QString origin; // caminho do ficheiro, preenchido na descoberta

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
            return fail(QStringLiteral("JSON inválido: %1").arg(parseError.errorString()));
        }
        if (!document.isObject()) {
            return fail(QStringLiteral("O manifesto deve ser um objecto JSON."));
        }

        const QJsonObject object = document.object();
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
            return fail(QStringLiteral("Identificador obrigatório em falta."));
        }
        // Reverse-DNS: pelo menos dois rótulos, começando por letra, sem espaços nem path.
        static const QRegularExpression idPattern(
            QStringLiteral("^[A-Za-z][A-Za-z0-9_-]*(\\.[A-Za-z][A-Za-z0-9_-]*)+\\z"));
        if (manifest.id.length() > 255 || !idPattern.match(manifest.id).hasMatch()) {
            return fail(QStringLiteral("Identificador reverse-DNS inválido: %1").arg(manifest.id));
        }
        if (!required("name", manifest.name) || !required("version", manifest.version) ||
            !required("author", manifest.author) || !required("license", manifest.license)) {
            return fail(
                QStringLiteral("Campos obrigatórios em falta: name, version, author, license."));
        }

        const QJsonValue apiValue = object.value(QStringLiteral("apiVersion"));
        if (!apiValue.isDouble() ||
            apiValue.toDouble() != static_cast<double>(supportedApiVersion)) {
            return fail(
                QStringLiteral("apiVersion incompatível; suportado: %1").arg(supportedApiVersion));
        }
        manifest.apiVersion = apiValue.toInt();

        const QJsonValue capabilitiesValue = object.value(QStringLiteral("capabilities"));
        if (!capabilitiesValue.isArray()) {
            return fail(QStringLiteral("Capacidades devem ser uma lista."));
        }
        const QStringList known = knownCapabilities();
        for (const QJsonValue& capability : capabilitiesValue.toArray()) {
            if (!capability.isString() || !known.contains(capability.toString())) {
                return fail(QStringLiteral("Capacidade desconhecida: %1")
                                .arg(capability.isString() ? capability.toString()
                                                           : QStringLiteral("<inválida>")));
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
