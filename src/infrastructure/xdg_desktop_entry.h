#pragma once

#include "domain/launch_entry.h"

#include <QString>
#include <QStringList>
#include <optional>

struct XdgDesktopEntry final {
    QString desktopId;
    QString name;
    QString icon;
    QString location;
    QStringList execTokens;
    bool noDisplay = false;
    bool tryExecMissing = false;
    QString error;

    [[nodiscard]] static std::optional<XdgDesktopEntry> find(const QString& desktopId);
};

struct LaunchCommand final {
    QString program;
    QStringList arguments;
    QString workingDirectory;
};

[[nodiscard]] std::optional<LaunchCommand> buildLaunchCommand(const XdgDesktopEntry& application,
                                                              const LaunchEntry& entry,
                                                              QString* error = nullptr);
