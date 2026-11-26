#pragma once

#include <QString>
#include <QStringList>

struct LaunchEntry final {
    QString id;
    QString workspaceId;
    QString desktopId;
    QString path;
    QStringList arguments;
    QString workingDirectory;
    QString type;
    int sortOrder = 0;
};
