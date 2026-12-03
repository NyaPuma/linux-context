#pragma once

#include "domain/display_snapshot.h"
#include "domain/window_layout.h"

#include <QList>
#include <QString>

// Perfil pertence ao workspace: uma recaptura da disposição bruta nunca apaga os outros perfis.
struct LayoutProfile final {
    QString id;
    QString workspaceId;
    QString name;
    QString outputKey;
    QString outputSerial;
    int width = 0;
    int height = 0;
    int scalePercent = 100;
    bool isDefault = false;
    QList<WindowRule> rules;
    QList<DisplaySnapshot> displays;
};

// Normalização mínima de perfil legado: 1 snapshot a partir dos escalares, sem inventar origem.
[[nodiscard]] inline DisplaySnapshot legacyDisplaySnapshot(const LayoutProfile& profile) {
    DisplaySnapshot snapshot;
    snapshot.name = profile.outputKey;
    snapshot.serialNumber = profile.outputSerial;
    snapshot.width = profile.width;
    snapshot.height = profile.height;
    snapshot.scalePercent = profile.scalePercent;
    snapshot.hasLogicalOrigin = false;
    return snapshot;
}
