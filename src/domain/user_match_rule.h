#pragma once

#include <QString>

struct UserMatchRule final {
    QString id;
    QString workspaceId;
    QString desktopFileName;
    QString resourceClass;
    QString windowRole;
    QString normalizedTitle;
    QString outputName;
    bool enabled = true;
};
