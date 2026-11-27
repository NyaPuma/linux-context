#pragma once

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
};
