#include "domain/plugin_manifest.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTextStream>

namespace {

int validate(const QString& path, QTextStream& out, QTextStream& err) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        err << QStringLiteral("plugin_tool: não foi possível ler '%1': %2\n")
                   .arg(path, file.errorString());
        return 1;
    }
    // Mesmo limite da descoberta: não ler ficheiros que a aplicação rejeitaria.
    if (file.size() > PluginManifest::maxManifestBytes) {
        err << QStringLiteral("plugin_tool: manifesto demasiado grande '%1' (limite: %2 bytes)\n")
                   .arg(path)
                   .arg(PluginManifest::maxManifestBytes);
        return 1;
    }
    QString error;
    const std::optional<PluginManifest> manifest = PluginManifest::parse(file.readAll(), &error);
    if (!manifest) {
        err << QStringLiteral("plugin_tool: manifesto inválido '%1': %2\n").arg(path, error);
        err << QStringLiteral(
            "Dica: consulte docs/PLUGIN_DEVELOPMENT.md para campos obrigatórios, apiVersion 1 e "
            "capacidades reconhecidas.\n");
        return 1;
    }
    out << QStringLiteral("plugin_tool: manifesto válido: %1 (%2)\n").arg(path, manifest->id);
    return 0;
}

int makeTemplate(const QString& id, const QString& name, QTextStream& out, QTextStream& err) {
    const QByteArray user = qgetenv("USER");
    QJsonObject object;
    object.insert(QStringLiteral("id"), id);
    object.insert(QStringLiteral("name"), name);
    object.insert(QStringLiteral("version"), QStringLiteral("0.1.0"));
    object.insert(QStringLiteral("author"),
                  user.isEmpty() ? QStringLiteral("desconhecido") : QString::fromLocal8Bit(user));
    object.insert(QStringLiteral("license"), QStringLiteral("MIT"));
    object.insert(QStringLiteral("apiVersion"), PluginManifest::supportedApiVersion);
    object.insert(QStringLiteral("capabilities"),
                  QJsonArray{QJsonValue(QStringLiteral("workspace.read"))});
    const QByteArray json = QJsonDocument(object).toJson(QJsonDocument::Indented);

    // Usa o mesmo analisador da descoberta: nunca emitir um template que a app rejeita.
    QString error;
    if (!PluginManifest::parse(json, &error)) {
        err << QStringLiteral("plugin_tool: não foi possível gerar o template: %1\n").arg(error);
        return 1;
    }
    out << QString::fromUtf8(json);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    QTextStream err(stderr);
    const QStringList args = QCoreApplication::arguments();
    if (args.size() == 3 && args.at(1) == QLatin1String("--validate")) {
        return validate(args.at(2), out, err);
    }
    if (args.size() == 4 && args.at(1) == QLatin1String("--template")) {
        return makeTemplate(args.at(2), args.at(3), out, err);
    }
    err << QStringLiteral("Uso: plugin_tool --validate <manifesto.json>\n")
        << QStringLiteral("     plugin_tool --template <id> <nome>\n");
    return 1;
}
