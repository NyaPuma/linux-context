#pragma once

#include "domain/window_identity.h"

#include <QList>
#include <QString>

struct WindowRule final {
    QString windowId;
    WindowSelector selector;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int desktop = -1;
    int screen = -1;
};

struct WindowLayout final {
    QString id;
    QString workspaceId;
    QString name;
    QList<WindowRule> windows;
};
