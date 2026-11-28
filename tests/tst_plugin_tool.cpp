#include "domain/plugin_manifest.h"

#include <QByteArray>
#include <QFile>
#include <QProcess>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>

#ifndef PLUGIN_TOOL_PATH
#define PLUGIN_TOOL_PATH ""
#endif

namespace {

bool runTool(const QStringList& arguments, QByteArray* output, QByteArray* errors, int* exitCode) {
    QProcess process;
    process.start(QString::fromUtf8(PLUGIN_TOOL_PATH), arguments);
    if (!process.waitForStarted(10000)) {
        return false;
    }
    if (!process.waitForFinished(10000)) {
        process.kill();
        process.waitForFinished();
        return false;
    }
    *output = process.readAllStandardOutput();
    *errors = process.readAllStandardError();
    *exitCode = process.exitCode();
    return process.exitStatus() == QProcess::NormalExit;
}

QByteArray writeManifest(const QTemporaryDir& directory, const QByteArray& data) {
    const QString path = directory.filePath(QStringLiteral("manifest.json"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) {
        return {};
    }
    file.close();
    return path.toUtf8();
}

struct ScopedUser final {
    explicit ScopedUser(const QByteArray& value) : previous(qgetenv("USER")) {
        qputenv("USER", value);
    }
    ~ScopedUser() {
        qputenv("USER", previous);
    }

    QByteArray previous;
};

} // namespace

class PluginToolTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void validateAcceptsValidManifest();
    void validateReportsInvalidManifest();
    void validateRejectsOversizedManifest();
    void templateOutputIsParseable();
    void templateRejectsInvalidId();
    void missingArgumentsFail();
};

void PluginToolTest::validateAcceptsValidManifest() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray data = R"({
  "id": "org.exemplo.relatorio",
  "name": "Relatório",
  "version": "0.1.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": 1,
  "capabilities": ["workspace.read"]
})";
    const QByteArray path = writeManifest(directory, data);
    QVERIFY(!path.isEmpty());

    QByteArray output;
    QByteArray errors;
    int exitCode = -1;
    QVERIFY(runTool({QStringLiteral("--validate"), QString::fromUtf8(path)}, &output, &errors,
                    &exitCode));
    QCOMPARE(exitCode, 0);
    QVERIFY2(errors.isEmpty(), errors.constData());
    QVERIFY(output.contains(QByteArrayLiteral("manifesto válido")));
}

void PluginToolTest::validateReportsInvalidManifest() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray path = writeManifest(directory, QByteArrayLiteral("{\"id\":\"bad\"}"));
    QVERIFY(!path.isEmpty());

    QByteArray output;
    QByteArray errors;
    int exitCode = -1;
    QVERIFY(runTool({QStringLiteral("--validate"), QString::fromUtf8(path)}, &output, &errors,
                    &exitCode));
    QCOMPARE(exitCode, 1);
    QVERIFY(errors.contains(QByteArrayLiteral("manifesto inválido")));
    QVERIFY(errors.contains(QByteArrayLiteral("Identificador reverse-DNS inválido")));
    QVERIFY(errors.contains(QByteArrayLiteral("docs/PLUGIN_DEVELOPMENT.md")));
}

void PluginToolTest::validateRejectsOversizedManifest() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray oversized(PluginManifest::maxManifestBytes + 1, ' ');
    const QByteArray path = writeManifest(directory, oversized);
    QVERIFY(!path.isEmpty());

    QByteArray output;
    QByteArray errors;
    int exitCode = -1;
    QVERIFY(runTool({QStringLiteral("--validate"), QString::fromUtf8(path)}, &output, &errors,
                    &exitCode));
    QCOMPARE(exitCode, 1);
    QVERIFY(output.isEmpty());
    QVERIFY(errors.contains(QByteArrayLiteral("demasiado grande")));
}

void PluginToolTest::templateOutputIsParseable() {
    const ScopedUser user(QByteArrayLiteral("autor.teste"));
    QByteArray output;
    QByteArray errors;
    int exitCode = -1;
    QVERIFY(runTool({QStringLiteral("--template"), QStringLiteral("org.exemplo.exemplo"),
                     QStringLiteral("Exemplo")},
                    &output, &errors, &exitCode));
    QCOMPARE(exitCode, 0);
    QVERIFY2(errors.isEmpty(), errors.constData());

    QString error;
    const std::optional<PluginManifest> manifest = PluginManifest::parse(output, &error);
    QVERIFY2(manifest.has_value(), qPrintable(error));
    QCOMPARE(manifest->id, QStringLiteral("org.exemplo.exemplo"));
    QCOMPARE(manifest->name, QStringLiteral("Exemplo"));
    QCOMPARE(manifest->version, QStringLiteral("0.1.0"));
    QCOMPARE(manifest->license, QStringLiteral("MIT"));
    QCOMPARE(manifest->author, QStringLiteral("autor.teste"));
    QCOMPARE(manifest->apiVersion, PluginManifest::supportedApiVersion);
    QCOMPARE(manifest->capabilities, QStringList{QStringLiteral("workspace.read")});
}

void PluginToolTest::templateRejectsInvalidId() {
    QByteArray output;
    QByteArray errors;
    int exitCode = -1;
    QVERIFY(runTool(
        {QStringLiteral("--template"), QStringLiteral("sem-dominio"), QStringLiteral("Exemplo")},
        &output, &errors, &exitCode));
    QCOMPARE(exitCode, 1);
    QVERIFY(output.isEmpty());
    QVERIFY(errors.contains(QByteArrayLiteral("Identificador reverse-DNS inválido")));
}

void PluginToolTest::missingArgumentsFail() {
    QByteArray output;
    QByteArray errors;
    int exitCode = -1;
    QVERIFY(runTool({QStringLiteral("--template")}, &output, &errors, &exitCode));
    QCOMPARE(exitCode, 1);
    QVERIFY(output.isEmpty());
    QVERIFY(errors.contains(QByteArrayLiteral("Uso: plugin_tool")));
}

QTEST_GUILESS_MAIN(PluginToolTest)

#include "tst_plugin_tool.moc"
