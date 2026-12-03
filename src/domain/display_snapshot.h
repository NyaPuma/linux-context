#pragma once

#include <QString>

// Snapshot passivo de uma saída no momento de captura do perfil.
struct DisplaySnapshot final {
    QString name;
    QString serialNumber;
    int width = 0;
    int height = 0;
    int scalePercent = 100;
    int logicalOriginX = 0;
    int logicalOriginY = 0;
    bool hasLogicalOrigin = false;
};
