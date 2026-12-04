#pragma once

#include <QString>

// Passive snapshot of an output at profile capture time.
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
