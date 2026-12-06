#include "domain/plugin_manifest.h"
#include "infrastructure/plugin_registry.h"

#include <KConfig>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

constexpr char kPluginId[] = "org.example.clock";

struct ScopedDataHome final {
    explicit ScopedDataHome(const QByteArray& path) : previous(qgetenv("XDG_DATA_HOME")) {
        qputenv("XDG_DATA_HOME", path);
    }
    ~ScopedDataHome() {
        qputenv("XDG_DATA_HOME", previous);
    }

    QByteArray previous;
};

QByteArray manifestData(int apiVersion = 1,
                        const QByteArray& capability = QByteArrayLiteral("window.list")) {
    return QByteArrayLiteral(R"({
  "id": "org.example.clock",
  "name": "Relogio de foco",
  "version": "1.2.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": %1,
  "capabilities": ["%2"],
  "description": "Mostra a hora no contexto"
})")
        .replace("%1", QByteArray::number(apiVersion))
        .replace("%2", capability);
}

void writeManifest(const QString& directory, const QString& fileName, const QByteArray& data) {
    QDir().mkpath(directory);
    QFile file(QDir(directory).filePath(fileName));
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << file.errorString();
        return;
    }
    file.write(data);
}

} // namespace

class PluginRegistryTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void validManifestParses();
    void invalidIdRejected();
    void incompatibleApiVersionRejected();
    void unknownCapabilityRejected();
    void unknownTopLevelKeyRejected();
    void untrustedPluginRemainsDisabled();
    void trustAndEnablePersist();
    void invalidManifestSkippedDuringDiscovery();
    void oversizedManifestSkippedDuringDiscovery();
};

void PluginRegistryTest::validManifestParses() {
    QString error;
    const auto manifest = PluginManifest::parse(manifestData(), &error);
    QVERIFY2(manifest.has_value(), qPrintable(error));
    QCOMPARE(manifest->id, QLatin1String(kPluginId));
    QCOMPARE(manifest->name, QStringLiteral("Relogio de foco"));
    QCOMPARE(manifest->version, QStringLiteral("1.2.0"));
    QCOMPARE(manifest->author, QStringLiteral("Ana Example"));
    QCOMPARE(manifest->license, QStringLiteral("MIT"));
    QCOMPARE(manifest->apiVersion, PluginManifest::supportedApiVersion);
    QCOMPARE(manifest->capabilities, QStringList({QStringLiteral("window.list")}));
    QCOMPARE(manifest->description, QStringLiteral("Mostra a hora no contexto"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void PluginRegistryTest::invalidIdRejected() {
    const QList<QByteArray> invalidIds = {
        QByteArrayLiteral("example"), QByteArrayLiteral("org..example"),
        QByteArrayLiteral("../org.evil"), QByteArrayLiteral("org example.plugin")};
    for (const QByteArray& invalidId : invalidIds) {
        QString error;
        const QByteArray data = manifestData().replace(QByteArrayLiteral(kPluginId), invalidId);
        QVERIFY(!PluginManifest::parse(data, &error).has_value());
        QVERIFY(!error.isEmpty());
    }
}

void PluginRegistryTest::incompatibleApiVersionRejected() {
    QString error;
    QVERIFY(!PluginManifest::parse(manifestData(PluginManifest::supportedApiVersion + 1), &error)
                 .has_value());
    QVERIFY(!error.isEmpty());
}

void PluginRegistryTest::unknownCapabilityRejected() {
    QString error;
    QVERIFY(!PluginManifest::parse(manifestData(1, QByteArrayLiteral("execShell")), &error)
                 .has_value());
    QVERIFY(!error.isEmpty());
}

void PluginRegistryTest::unknownTopLevelKeyRejected() {
    QString error;
    const QByteArray data = QByteArrayLiteral(R"({
  "id": "org.example.clock",
  "name": "Relogio de foco",
  "version": "1.2.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": 1,
  "capabilities": ["window.list"],
  "description": "Mostra a hora no contexto",
  "script": "evil.js"
})");
    QVERIFY(!PluginManifest::parse(data, &error).has_value());
    QVERIFY(error.contains(QStringLiteral("Unknown"), Qt::CaseInsensitive));
    QVERIFY(error.contains(QStringLiteral("script")));

    // Known schema still accepted.
    QString okError;
    QVERIFY2(PluginManifest::parse(manifestData(), &okError).has_value(), qPrintable(okError));
}

void PluginRegistryTest::untrustedPluginRemainsDisabled() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const ScopedDataHome dataHome(directory.path().toUtf8());
    writeManifest(QDir(directory.path()).filePath(QStringLiteral("linuxcontext/plugins")),
                  QStringLiteral("clock.json"), manifestData());

    KConfig config(directory.filePath(QStringLiteral("plugins.rc")), KConfig::SimpleConfig);
    PluginRegistry registry(&config);
    registry.discover();

    QVERIFY(registry.available().contains(QLatin1String(kPluginId)));
    QVERIFY(registry.trusted().isEmpty());
    QVERIFY(!registry.isEnabled(QLatin1String(kPluginId)));

    registry.setEnabled(QLatin1String(kPluginId), true);
    QVERIFY(registry.trusted().isEmpty());
    QVERIFY(!registry.isEnabled(QLatin1String(kPluginId)));
}

void PluginRegistryTest::trustAndEnablePersist() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const ScopedDataHome dataHome(directory.path().toUtf8());
    writeManifest(QDir(directory.path()).filePath(QStringLiteral("linuxcontext/plugins")),
                  QStringLiteral("clock.json"), manifestData());

    const QString configPath = directory.filePath(QStringLiteral("plugins.rc"));
    KConfig config(configPath, KConfig::SimpleConfig);
    PluginRegistry registry(&config);
    registry.discover();

    registry.trust(QLatin1String(kPluginId));
    QVERIFY(registry.trusted().contains(QLatin1String(kPluginId)));
    QVERIFY(!registry.isEnabled(QLatin1String(kPluginId))); // trusting does not enable

    registry.setEnabled(QLatin1String(kPluginId), true);
    QVERIFY(registry.isEnabled(QLatin1String(kPluginId)));
    config.sync();

    KConfig reloaded(configPath, KConfig::SimpleConfig);
    PluginRegistry restored(&reloaded);
    restored.discover();
    QVERIFY(restored.trusted().contains(QLatin1String(kPluginId)));
    QVERIFY(restored.isEnabled(QLatin1String(kPluginId)));

    restored.untrust(QLatin1String(kPluginId));
    QVERIFY(restored.trusted().isEmpty());
    QVERIFY(!restored.isEnabled(QLatin1String(kPluginId)));
    reloaded.sync();

    KConfig reloadedAgain(configPath, KConfig::SimpleConfig);
    PluginRegistry finalRegistry(&reloadedAgain);
    finalRegistry.discover();
    QVERIFY(finalRegistry.trusted().isEmpty());
    QVERIFY(!finalRegistry.isEnabled(QLatin1String(kPluginId)));
}

void PluginRegistryTest::invalidManifestSkippedDuringDiscovery() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const ScopedDataHome dataHome(directory.path().toUtf8());
    const QString pluginDirectory =
        QDir(directory.path()).filePath(QStringLiteral("linuxcontext/plugins"));
    writeManifest(pluginDirectory, QStringLiteral("bad.json"),
                  QByteArrayLiteral("{\"id\":\"bad\"}"));
    writeManifest(pluginDirectory, QStringLiteral("clock.json"), manifestData());

    KConfig config(directory.filePath(QStringLiteral("plugins.rc")), KConfig::SimpleConfig);
    PluginRegistry registry(&config);
    registry.discover();

    QCOMPARE(registry.available().size(), 1);
    QVERIFY(registry.available().contains(QLatin1String(kPluginId)));
}

void PluginRegistryTest::oversizedManifestSkippedDuringDiscovery() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const ScopedDataHome dataHome(directory.path().toUtf8());
    const QString pluginDirectory =
        QDir(directory.path()).filePath(QStringLiteral("linuxcontext/plugins"));
    QByteArray oversized = manifestData();
    oversized.append(QByteArray(300 * 1024, ' '));
    writeManifest(pluginDirectory, QStringLiteral("huge.json"), oversized);
    writeManifest(pluginDirectory, QStringLiteral("clock.json"), manifestData());

    KConfig config(directory.filePath(QStringLiteral("plugins.rc")), KConfig::SimpleConfig);
    PluginRegistry registry(&config);
    registry.discover();

    QCOMPARE(registry.available().size(), 1);
    QVERIFY(registry.available().contains(QLatin1String(kPluginId)));
}

QTEST_GUILESS_MAIN(PluginRegistryTest)

#include "tst_plugin_registry.moc"
