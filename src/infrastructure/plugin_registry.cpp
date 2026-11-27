#include "plugin_registry.h"

#include "infrastructure/file_permissions.h"

#include <KConfig>
#include <KConfigGroup>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QVariantMap>

namespace {

constexpr char kPluginsGroup[] = "Plugins";
constexpr char kTrustedKey[] = "trusted";
constexpr char kEnabledKey[] = "enabled";
constexpr char kPluginDirectory[] = "linuxcontext/plugins";
constexpr qint64 kMaxManifestBytes = 256 * 1024;

KConfigGroup stateGroup(KConfig* config, const QString& id) {
    KConfigGroup pluginsGroup(config, QLatin1String(kPluginsGroup));
    return KConfigGroup(&pluginsGroup, id);
}

void restrictConfigPermissions(const KConfig* config) {
    FilePermissions::restrictToOwner(
        FilePermissions::configFilePath(config->name(), config->locationType()));
}

} // namespace

PluginRegistry::PluginRegistry(KConfig* config, QObject* parent)
    : QObject(parent), m_config(config) {}

int PluginRegistry::indexOf(const QString& id) const {
    for (int index = 0; index < m_available.size(); ++index) {
        if (m_available.at(index).id == id) {
            return index;
        }
    }
    return -1;
}

bool PluginRegistry::isTrusted(const QString& id) const {
    return stateGroup(m_config, id).readEntry(kTrustedKey, false);
}

void PluginRegistry::discover() {
    m_available.clear();

    const QString directoryPath =
        QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
            .filePath(QLatin1String(kPluginDirectory));
    QDir directory(directoryPath);
    const QStringList files = directory.exists() ? directory.entryList({QStringLiteral("*.json")},
                                                                       QDir::Files, QDir::Name)
                                                 : QStringList();
    for (const QString& fileName : files) {
        QFile file(directory.filePath(fileName));
        if (!file.open(QIODevice::ReadOnly)) {
            qWarning().noquote() << "Não foi possível ler o manifesto:" << file.fileName();
            continue;
        }
        if (file.size() > kMaxManifestBytes) {
            qWarning().noquote() << "Manifesto demasiado grande, ignorado:" << file.fileName();
            continue;
        }
        QString error;
        const std::optional<PluginManifest> manifest =
            PluginManifest::parse(file.readAll(), &error);
        if (!manifest) {
            qWarning().noquote() << "Manifesto rejeitado:" << file.fileName() << error;
            continue;
        }
        if (indexOf(manifest->id) >= 0) {
            qWarning().noquote() << "Identificador duplicado ignorado:" << manifest->id;
            continue;
        }
        PluginManifest accepted = *manifest;
        accepted.origin = file.fileName();
        m_available.append(accepted);
    }
    Q_EMIT changed();
}

QVariantList PluginRegistry::plugins() const {
    QVariantList result;
    for (const PluginManifest& manifest : m_available) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), manifest.id);
        entry.insert(QStringLiteral("name"), manifest.name);
        entry.insert(QStringLiteral("version"), manifest.version);
        entry.insert(QStringLiteral("author"), manifest.author);
        entry.insert(QStringLiteral("license"), manifest.license);
        entry.insert(QStringLiteral("apiVersion"), manifest.apiVersion);
        entry.insert(QStringLiteral("capabilities"), manifest.capabilities);
        entry.insert(QStringLiteral("description"), manifest.description);
        entry.insert(QStringLiteral("origin"), manifest.origin);
        entry.insert(QStringLiteral("trusted"), isTrusted(manifest.id));
        entry.insert(QStringLiteral("enabled"), isEnabled(manifest.id));
        result.append(entry);
    }
    return result;
}

QStringList PluginRegistry::available() const {
    QStringList ids;
    for (const PluginManifest& manifest : m_available) {
        ids.append(manifest.id);
    }
    return ids;
}

QStringList PluginRegistry::trusted() const {
    QStringList ids;
    for (const PluginManifest& manifest : m_available) {
        if (isTrusted(manifest.id)) {
            ids.append(manifest.id);
        }
    }
    return ids;
}

bool PluginRegistry::isEnabled(const QString& id) const {
    return isTrusted(id) && stateGroup(m_config, id).readEntry(kEnabledKey, false);
}

QStringList PluginRegistry::knownCapabilities() const {
    return PluginManifest::knownCapabilities();
}

void PluginRegistry::trust(const QString& id) {
    if (indexOf(id) < 0) {
        qWarning().noquote() << "Plugin não descoberto, não é possível confiar:" << id;
        return;
    }
    KConfigGroup group = stateGroup(m_config, id);
    if (group.readEntry(kTrustedKey, false)) {
        return;
    }
    group.writeEntry(kTrustedKey, true);
    group.writeEntry(kEnabledKey, false); // confiar nunca activa automaticamente
    m_config->sync();
    restrictConfigPermissions(m_config);
    Q_EMIT changed();
}

void PluginRegistry::untrust(const QString& id) {
    KConfigGroup group = stateGroup(m_config, id);
    if (!group.readEntry(kTrustedKey, false) && !group.readEntry(kEnabledKey, false)) {
        return;
    }
    group.writeEntry(kTrustedKey, false);
    group.writeEntry(kEnabledKey, false);
    m_config->sync();
    restrictConfigPermissions(m_config);
    Q_EMIT changed();
}

void PluginRegistry::setEnabled(const QString& id, bool enabled) {
    if (indexOf(id) < 0 || !isTrusted(id)) {
        qWarning().noquote() << "Plugin não descoberto ou não confiável:" << id;
        return;
    }
    KConfigGroup group = stateGroup(m_config, id);
    if (group.readEntry(kEnabledKey, false) == enabled) {
        return;
    }
    group.writeEntry(kEnabledKey, enabled);
    m_config->sync();
    restrictConfigPermissions(m_config);
    Q_EMIT changed();
}
