#pragma once

#include "domain/automation.h"
#include "domain/launch_entry.h"
#include "domain/layout_profile.h"
#include "domain/user_match_rule.h"
#include "domain/window_layout.h"
#include "domain/workspace.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <optional>

class WorkspaceRepository;

class WorkspaceSerializer final {
  public:
    static QJsonObject exportWorkspace(const Workspace& workspace, QList<LaunchEntry> launchEntries,
                                       std::optional<WindowLayout> windowLayout,
                                       QList<Automation> automations,
                                       QList<LayoutProfile> profiles = {},
                                       QList<UserMatchRule> userRules = {});
    static bool validIconName(const QString& value);
    static bool validAccentColor(const QString& value);
    static bool validate(const QByteArray& data, QString* error = nullptr);
    static std::optional<Workspace> importWorkspace(const QByteArray& data,
                                                    WorkspaceRepository* repository,
                                                    QString* error = nullptr);
};
