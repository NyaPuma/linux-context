#pragma once

#include "domain/plugin_manifest.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class KConfig;

class PluginRegistry final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList plugins READ plugins NOTIFY changed)
    Q_PROPERTY(QStringList available READ available NOTIFY changed)
    Q_PROPERTY(QStringList trusted READ trusted NOTIFY changed)
    Q_PROPERTY(QStringList knownCapabilities READ knownCapabilities CONSTANT)

  public:
    explicit PluginRegistry(KConfig* config, QObject* parent = nullptr);

    [[nodiscard]] QVariantList plugins() const;
    [[nodiscard]] QStringList available() const;
    [[nodiscard]] QStringList trusted() const;
    [[nodiscard]] bool isEnabled(const QString& id) const;
    [[nodiscard]] QStringList knownCapabilities() const;

    Q_INVOKABLE void discover();
    Q_INVOKABLE void trust(const QString& id);
    Q_INVOKABLE void untrust(const QString& id);
    Q_INVOKABLE void setEnabled(const QString& id, bool enabled);

  Q_SIGNALS:
    void changed();

  private:
    [[nodiscard]] int indexOf(const QString& id) const;
    [[nodiscard]] bool isTrusted(const QString& id) const;

    KConfig* m_config = nullptr;
    QList<PluginManifest> m_available;
};
