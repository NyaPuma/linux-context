#include "activation_service.h"

#include "application/layout_compatibility.h"
#include "application/window_startup_tracker.h"
#include "domain/window_identity.h"
#include "infrastructure/compositor_backends.h"
#include "infrastructure/xdg_desktop_entry.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace {

enum class Kind : std::uint8_t { Application, File, Url, Invalid };

Kind kindOf(const LaunchEntry& entry) {
    const QString type = entry.type.trimmed().toLower();
    if (type.isEmpty()) {
        if (!entry.desktopId.isEmpty()) {
            return Kind::Application;
        }
        const QUrl url(entry.path, QUrl::TolerantMode);
        return url.scheme().isEmpty() ? Kind::File : Kind::Url;
    }
    if (type == QStringLiteral("application") || type == QStringLiteral("app")) {
        return Kind::Application;
    }
    if (type == QStringLiteral("file") || type == QStringLiteral("folder") ||
        type == QStringLiteral("directory")) {
        return Kind::File;
    }
    if (type == QStringLiteral("url")) {
        return Kind::Url;
    }
    return Kind::Invalid;
}

QString statusText(LaunchStatus status) {
    switch (status) {
    case LaunchStatus::Launched:
        return QStringLiteral("Started");
    case LaunchStatus::MissingApplication:
        return QStringLiteral("Application not found");
    case LaunchStatus::InvalidEntry:
        return QStringLiteral("Invalid entry");
    case LaunchStatus::Failed:
        return QStringLiteral("Failed");
    case LaunchStatus::Cancelled:
        return QStringLiteral("Cancelled");
    case LaunchStatus::TimedOut:
        return QStringLiteral("Timed out");
    }
    return QStringLiteral("Failed");
}

bool validLocalPath(const QString& path) {
    return !path.isEmpty() && !path.contains(QStringLiteral("..")) && QFileInfo::exists(path);
}

QString backendStatusName(CapabilityStatus status) {
    switch (status) {
    case CapabilityStatus::Supported:
        return QStringLiteral("supported");
    case CapabilityStatus::Unsupported:
        return QStringLiteral("unsupported");
    case CapabilityStatus::Unavailable:
        return QStringLiteral("unavailable");
    case CapabilityStatus::PermissionRequired:
        return QStringLiteral("permission-required");
    case CapabilityStatus::Failed:
        return QStringLiteral("failed");
    }
    return QStringLiteral("failed");
}

QString capabilityName(Capability capability) {
    switch (capability) {
    case Capability::EnumerateWindows:
        return QStringLiteral("Enumerate windows");
    case Capability::MoveResizeWindows:
        return QStringLiteral("Move and resize windows");
    case Capability::SwitchVirtualDesktop:
        return QStringLiteral("Switch virtual desktop");
    case Capability::MoveWindowBetweenDesktops:
        return QStringLiteral("Move window between desktops");
    case Capability::IdentifyDisplays:
        return QStringLiteral("Identify displays");
    }
    return QStringLiteral("Unknown capability");
}

QString compositorName(Compositor compositor) {
    switch (compositor) {
    case Compositor::PlasmaWayland:
        return QStringLiteral("KDE Plasma / Wayland");
    case Compositor::PlasmaX11:
        return QStringLiteral("KDE Plasma / X11");
    case Compositor::GnomeWayland:
        return QStringLiteral("GNOME / Wayland");
    case Compositor::Sway:
        return QStringLiteral("Sway");
    case Compositor::Hyprland:
        return QStringLiteral("Hyprland");
    case Compositor::Unknown:
        return QStringLiteral("unidentified");
    }
    return QStringLiteral("unidentified");
}

constexpr std::array kKnownCapabilities = {
    Capability::EnumerateWindows,     Capability::MoveResizeWindows,
    Capability::SwitchVirtualDesktop, Capability::MoveWindowBetweenDesktops,
    Capability::IdentifyDisplays,
};

[[nodiscard]] bool strongEnough(MatchConfidence confidence) {
    return confidence == MatchConfidence::High || confidence == MatchConfidence::Exact;
}

// A layout with no stable hints uses only the original session windowId.
[[nodiscard]] bool legacyOnly(const WindowSelector& selector) {
    return !selector.legacyWindowId.isEmpty() && selector.desktopFileName.isEmpty() &&
           selector.resourceClass.isEmpty() && selector.resourceName.isEmpty() &&
           selector.windowRole.isEmpty() && selector.normalizedTitle.isEmpty() &&
           selector.titleKey.isEmpty() && selector.outputName.isEmpty() &&
           selector.outputSerial.isEmpty();
}

[[nodiscard]] QString selectorLabel(const WindowSelector& selector, int index) {
    // An old window gets a new windowId: the legacy ID is the least useful hint in the error.
    QString leaf = selector.normalizedTitle;
    if (leaf.isEmpty()) {
        leaf = selector.windowRole;
    }
    if (leaf.isEmpty()) {
        leaf = selector.desktopFileName;
    }
    if (leaf.isEmpty()) {
        leaf = selector.resourceClass;
    }
    if (leaf.isEmpty()) {
        leaf = selector.legacyWindowId;
    }
    if (leaf.isEmpty()) {
        leaf = QString::number(index);
    }
    const QString appIdentity =
        !selector.desktopFileName.isEmpty() ? selector.desktopFileName : selector.resourceClass;
    if (!appIdentity.isEmpty() && appIdentity != leaf) {
        return QStringLiteral("%1 (%2)").arg(appIdentity, leaf);
    }
    return leaf;
}

void reportRestoreBackend(const WindowLayout& layout,
                          const std::function<void(const QString&)>& report,
                          const BackendResult& result) {
    const QString status = backendStatusName(result.status);
    if (result.status != CapabilityStatus::Supported) {
        report(QStringLiteral("Failed to restore windows [backend: %1]: %2")
                   .arg(status, result.message.isEmpty() ? QStringLiteral("no backend detail")
                                                         : result.message));
        return;
    }
    report(QStringLiteral("Layout restored: %1 window(s) [backend: %2]")
               .arg(layout.windows.size())
               .arg(status));
}

[[nodiscard]] QString issueDetails(const QList<LayoutCompatibilityIssue>& issues) {
    QStringList messages;
    for (const LayoutCompatibilityIssue& issue : issues) {
        messages.append(issue.message);
    }
    return messages.join(QStringLiteral("; "));
}

[[nodiscard]] QStringList previewApplicationLines(const LaunchEntry& entry) {
    const auto application = XdgDesktopEntry::find(entry.desktopId);
    if (!application.has_value()) {
        return {QStringLiteral("Application not found: %1").arg(entry.desktopId)};
    }
    if (!application->error.isEmpty()) {
        return {QStringLiteral("Invalid application: %1").arg(entry.desktopId)};
    }
    if (application->tryExecMissing) {
        return {QStringLiteral("Application unavailable: %1").arg(entry.desktopId)};
    }
    QString commandError;
    const auto command = buildLaunchCommand(*application, entry, &commandError);
    if (!command.has_value()) {
        return {QStringLiteral("Invalid action: %1").arg(commandError)};
    }
    const QString name = application->name.isEmpty() ? application->desktopId : application->name;
    return {
        QStringLiteral("Application: %1 (%2)").arg(name, entry.desktopId),
        QStringLiteral("Executable: %1").arg(command->program),
        QStringLiteral("Arguments: %1")
            .arg(command->arguments.isEmpty() ? QStringLiteral("(none)")
                                              : command->arguments.join(u' ')),
        QStringLiteral("Working directory: %1")
            .arg(command->workingDirectory.isEmpty() ? QStringLiteral("(default)")
                                                     : command->workingDirectory),
    };
}

[[nodiscard]] QList<DisplaySnapshot> normalizedProfileDisplays(const LayoutProfile& profile) {
    if (!profile.displays.isEmpty()) {
        return profile.displays;
    }
    const DisplaySnapshot legacy = legacyDisplaySnapshot(profile);
    if (legacy.serialNumber.isEmpty() && legacy.name.isEmpty()) {
        return {};
    }
    if (legacy.width <= 0 || legacy.height <= 0 || legacy.scalePercent <= 0) {
        return {};
    }
    return {legacy};
}

[[nodiscard]] int findActualDisplayIndex(const QList<DisplayInfo>& displays,
                                         const DisplaySnapshot& saved) {
    if (!saved.serialNumber.isEmpty()) {
        for (int i = 0; i < displays.size(); ++i) {
            if (displays.at(i).serialNumber == saved.serialNumber) {
                return i;
            }
        }
        return -1;
    }
    if (!saved.name.isEmpty()) {
        for (int i = 0; i < displays.size(); ++i) {
            if (displays.at(i).name == saved.name) {
                return i;
            }
        }
    }
    return -1;
}

struct RemapResult final {
    bool ok = false;
    QString reason;
    QList<WindowRule> rules;
};

struct DisplayMapping final {
    int actualIndex = -1;
    int deltaX = 0;
    int deltaY = 0;
    bool applyDelta = false;
};

struct DisplayMappingTable final {
    QHash<QString, DisplayMapping> bySerial;
    QHash<QString, DisplayMapping> byName;
    QSet<QString> ambiguousNames;
};

[[nodiscard]] std::optional<DisplayMappingTable>
buildDisplayMappingTable(const QList<DisplaySnapshot>& savedDisplays,
                         const QList<DisplayInfo>& displays, QString* reason) {
    DisplayMappingTable table;
    for (const DisplaySnapshot& saved : savedDisplays) {
        const int actualIndex = findActualDisplayIndex(displays, saved);
        if (actualIndex < 0 || actualIndex >= displays.size()) {
            const QString label = !saved.serialNumber.isEmpty()
                                      ? QStringLiteral("serial %1").arg(saved.serialNumber)
                                      : saved.name;
            *reason = QStringLiteral("output '%1' missing from current inventory").arg(label);
            return std::nullopt;
        }
        const DisplayInfo& actual = displays.at(actualIndex);
        DisplayMapping mapping;
        mapping.actualIndex = actualIndex;
        mapping.applyDelta = saved.hasLogicalOrigin && actual.hasLogicalOrigin;
        if (mapping.applyDelta) {
            mapping.deltaX = actual.logicalOriginX - saved.logicalOriginX;
            mapping.deltaY = actual.logicalOriginY - saved.logicalOriginY;
        }
        if (!saved.serialNumber.isEmpty()) {
            table.bySerial.insert(saved.serialNumber, mapping);
        }
        if (!saved.name.isEmpty()) {
            if (table.ambiguousNames.contains(saved.name) || table.byName.contains(saved.name)) {
                table.byName.remove(saved.name);
                table.ambiguousNames.insert(saved.name);
            } else {
                table.byName.insert(saved.name, mapping);
            }
        }
    }
    return table;
}

[[nodiscard]] const DisplayMapping* resolveRuleMapping(const WindowRule& source, int index,
                                                       const DisplayMappingTable& table,
                                                       QString* reason) {
    const QString& serial = source.selector.outputSerial;
    const QString& name = source.selector.outputName;
    if (!serial.isEmpty()) {
        const auto it = table.bySerial.constFind(serial);
        if (it != table.bySerial.constEnd()) {
            return &it.value();
        }
    } else if (!name.isEmpty()) {
        if (table.ambiguousNames.contains(name)) {
            *reason =
                QStringLiteral("rule %1 references ambiguous output: %2").arg(index).arg(name);
            return nullptr;
        }
        const auto it = table.byName.constFind(name);
        if (it != table.byName.constEnd()) {
            return &it.value();
        }
    }
    *reason = QStringLiteral("rule %1 references output outside profile topology").arg(index);
    return nullptr;
}

[[nodiscard]] std::optional<WindowRule> remapRule(const WindowRule& source, int index,
                                                  const DisplayMapping& mapping,
                                                  const QList<DisplayInfo>& displays,
                                                  QString* reason) {
    if (mapping.actualIndex < 0 || mapping.actualIndex >= displays.size()) {
        *reason = QStringLiteral("invalid monitor mapping");
        return std::nullopt;
    }
    const DisplayInfo& actual = displays.at(mapping.actualIndex);
    WindowRule rule = source;
    if (mapping.applyDelta) {
        rule.x = source.x + mapping.deltaX;
        rule.y = source.y + mapping.deltaY;
    }
    rule.screen = mapping.actualIndex;
    rule.selector.outputName = actual.name;
    rule.selector.outputSerial = actual.serialNumber;

    if (rule.width <= 0 || rule.height <= 0) {
        *reason = QStringLiteral("rule %1 has invalid geometry after transformation").arg(index);
        return std::nullopt;
    }
    // Fail closed on obviously invalid transformed geometry. Absolute coords may be negative
    // in multi-monitor layouts, so only reject extreme overflow relative to actual display.
    const long long maxAbs = 1'000'000LL;
    if (std::abs(static_cast<long long>(rule.x)) > maxAbs ||
        std::abs(static_cast<long long>(rule.y)) > maxAbs) {
        *reason = QStringLiteral("rule %1 has invalid coordinates after transformation").arg(index);
        return std::nullopt;
    }
    return rule;
}

[[nodiscard]] RemapResult remapProfileRules(const LayoutProfile& profile,
                                            const QList<DisplayInfo>& displays) {
    const QList<DisplaySnapshot> savedDisplays = normalizedProfileDisplays(profile);
    if (savedDisplays.isEmpty()) {
        return {false, QStringLiteral("profile topology unavailable"), {}};
    }

    QString reason;
    const auto table = buildDisplayMappingTable(savedDisplays, displays, &reason);
    if (!table.has_value()) {
        return {false, reason, {}};
    }

    QList<WindowRule> remapped;
    remapped.reserve(profile.rules.size());
    for (int i = 0; i < profile.rules.size(); ++i) {
        const WindowRule& source = profile.rules.at(i);
        const DisplayMapping* mapping = resolveRuleMapping(source, i, *table, &reason);
        if (mapping == nullptr) {
            return {false, reason, {}};
        }
        const auto rule = remapRule(source, i, *mapping, displays, &reason);
        if (!rule.has_value()) {
            return {false, reason, {}};
        }
        remapped.append(*rule);
    }

    return {true, {}, remapped};
}

// Nothing is chosen at random: incompatible profiles are excluded and ambiguity fails closed.
[[nodiscard]] std::optional<LayoutProfile>
selectCompatibleProfile(const QList<LayoutProfile>& profiles, const QList<DisplayInfo>& displays,
                        int desktopCount, QString* reason) {
    QList<LayoutProfile> compatible;
    QStringList rejected;
    for (const LayoutProfile& profile : profiles) {
        const LayoutCompatibilityResult result =
            LayoutCompatibility::check(profile, displays, desktopCount);
        if (result.compatible) {
            compatible.append(profile);
            continue;
        }
        rejected.append(QStringLiteral("'%1': %2").arg(profile.name, issueDetails(result.issues)));
    }
    if (compatible.isEmpty()) {
        *reason =
            QStringLiteral("no compatible profile (%1)").arg(rejected.join(QStringLiteral(" | ")));
        return std::nullopt;
    }
    if (compatible.size() > 1) {
        QList<LayoutProfile> defaults;
        for (const LayoutProfile& profile : compatible) {
            if (profile.isDefault) {
                defaults.append(profile);
            }
        }
        if (defaults.size() == 1) {
            return defaults.first();
        }
        *reason = QStringLiteral("ambiguous selection among %1 compatible profiles")
                      .arg(compatible.size());
        return std::nullopt;
    }
    return compatible.first();
}

struct RestoreResolution final {
    bool ok = false;
    WindowLayout layout;
    QString error;
};

[[nodiscard]] RestoreResolution
resolveRestoreProfile(const QList<LayoutProfile>& profiles, const LayoutProfile& manualProfile,
                      bool manualSelection, const QList<DisplayInfo>& displays, int desktopCount) {
    QString reason;
    LayoutProfile selected;
    if (!manualSelection) {
        const std::optional<LayoutProfile> chosen =
            selectCompatibleProfile(profiles, displays, desktopCount, &reason);
        if (!chosen.has_value()) {
            return {false, {}, reason};
        }
        selected = *chosen;
    } else {
        selected = manualProfile;
    }
    const LayoutCompatibilityResult compatibility =
        LayoutCompatibility::check(selected, displays, desktopCount);
    if (!compatibility.compatible) {
        return {false,
                {},
                QStringLiteral("profile '%1' is incompatible: %2")
                    .arg(selected.name, issueDetails(compatibility.issues))};
    }
    const RemapResult remap = remapProfileRules(selected, displays);
    if (!remap.ok) {
        return {
            false,
            {},
            QStringLiteral("profile '%1' is incompatible: %2").arg(selected.name, remap.reason)};
    }
    WindowLayout layout;
    layout.id = selected.id;
    layout.workspaceId = selected.workspaceId;
    layout.name = selected.name;
    layout.windows = remap.rules;
    return {true, layout, {}};
}

[[nodiscard]] QString unresolvedDetail(const QString& message, const QList<WindowMatch>& matches,
                                       const WindowLayout& layout) {
    QStringList unresolved;
    for (const WindowMatch& match : matches) {
        if (strongEnough(match.confidence) || match.ruleIndex < 0 ||
            match.ruleIndex >= layout.windows.size()) {
            continue;
        }
        const WindowSelector& selector = layout.windows.at(match.ruleIndex).selector;
        const QString label = selectorLabel(selector, match.ruleIndex);
        if (match.reason == QStringLiteral("missing-application")) {
            QString appIdentity = selector.desktopFileName;
            if (appIdentity.isEmpty()) {
                appIdentity = selector.resourceClass.isEmpty() ? label : selector.resourceClass;
            }
            unresolved.append(QStringLiteral("Application not found: %1").arg(appIdentity));
        } else if (match.reason == QStringLiteral("ambiguous")) {
            unresolved.append(QStringLiteral("Ambiguous match: %1").arg(label));
        } else {
            unresolved.append(QStringLiteral("Missing window: %1").arg(label));
        }
    }
    return unresolved.isEmpty() ? message
                                : QStringLiteral("%1 (%2)").arg(message, unresolved.join(u';'));
}

[[nodiscard]] QString canonicalMonitorIdentity(const QString& serial, const QString& name) {
    return serial.isEmpty() ? name : serial;
}

[[nodiscard]] QString topologyKeyForDisplays(const QList<DisplayInfo>& displays) {
    QStringList keys;
    keys.reserve(displays.size());
    for (const DisplayInfo& display : displays) {
        keys.append(canonicalMonitorIdentity(display.serialNumber, display.name));
    }
    std::sort(keys.begin(), keys.end());
    return keys.join(u'\n');
}

[[nodiscard]] QString topologyKeyForSnapshots(const QList<DisplaySnapshot>& displays) {
    QStringList keys;
    keys.reserve(displays.size());
    for (const DisplaySnapshot& display : displays) {
        keys.append(canonicalMonitorIdentity(display.serialNumber, display.name));
    }
    std::sort(keys.begin(), keys.end());
    return keys.join(u'\n');
}

[[nodiscard]] bool isCompleteInventory(const QList<DisplayInfo>& displays, QString* reason) {
    if (displays.isEmpty()) {
        *reason = QStringLiteral("display inventory is empty");
        return false;
    }
    QSet<QString> identities;
    for (const DisplayInfo& display : displays) {
        const QString identity = canonicalMonitorIdentity(display.serialNumber, display.name);
        if (identity.isEmpty()) {
            *reason = QStringLiteral("monitor without identity in inventory");
            return false;
        }
        if (identities.contains(identity)) {
            *reason = QStringLiteral("duplicate monitor identity in inventory: %1").arg(identity);
            return false;
        }
        identities.insert(identity);
        if (display.width <= 0 || display.height <= 0 || display.scale <= 0.0) {
            *reason = QStringLiteral("invalid geometry/scale for monitor %1").arg(identity);
            return false;
        }
        if (!display.hasLogicalOrigin) {
            *reason = QStringLiteral("missing logical origin for monitor %1").arg(identity);
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool sameDisplayInventory(const QList<DisplayInfo>& a, const QList<DisplayInfo>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    QList<DisplayInfo> left = a;
    QList<DisplayInfo> right = b;
    const auto less = [](const DisplayInfo& lhs, const DisplayInfo& rhs) {
        const QString lKey = canonicalMonitorIdentity(lhs.serialNumber, lhs.name);
        const QString rKey = canonicalMonitorIdentity(rhs.serialNumber, rhs.name);
        if (lKey != rKey) {
            return lKey < rKey;
        }
        if (lhs.serialNumber != rhs.serialNumber) {
            return lhs.serialNumber < rhs.serialNumber;
        }
        return lhs.name < rhs.name;
    };
    std::sort(left.begin(), left.end(), less);
    std::sort(right.begin(), right.end(), less);
    for (int i = 0; i < left.size(); ++i) {
        const DisplayInfo& da = left.at(i);
        const DisplayInfo& db = right.at(i);
        if (canonicalMonitorIdentity(da.serialNumber, da.name) !=
                canonicalMonitorIdentity(db.serialNumber, db.name) ||
            da.serialNumber != db.serialNumber || da.name != db.name || da.width != db.width ||
            da.height != db.height || da.scale != db.scale || da.desktopCount != db.desktopCount ||
            da.logicalOriginX != db.logicalOriginX || da.logicalOriginY != db.logicalOriginY ||
            da.hasLogicalOrigin != db.hasLogicalOrigin) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] DisplaySnapshot snapshotFromDisplayInfo(const DisplayInfo& display) {
    DisplaySnapshot snapshot;
    snapshot.name = display.name;
    snapshot.serialNumber = display.serialNumber;
    snapshot.width = display.width;
    snapshot.height = display.height;
    snapshot.scalePercent = static_cast<int>(std::lround(display.scale * 100.0));
    snapshot.logicalOriginX = display.logicalOriginX;
    snapshot.logicalOriginY = display.logicalOriginY;
    snapshot.hasLogicalOrigin = display.hasLogicalOrigin;
    return snapshot;
}

[[nodiscard]] const DisplayInfo* findInventoryDisplay(const QList<DisplayInfo>& displays,
                                                      const QString& outputSerial,
                                                      const QString& outputName, QString* reason) {
    if (!outputSerial.isEmpty()) {
        const DisplayInfo* match = nullptr;
        int matches = 0;
        for (const DisplayInfo& display : displays) {
            if (display.serialNumber == outputSerial) {
                match = &display;
                ++matches;
            }
        }
        if (matches == 1) {
            return match;
        }
        if (matches == 0) {
            *reason =
                QStringLiteral("monitor with serial '%1' missing from inventory").arg(outputSerial);
            return nullptr;
        }
        *reason = QStringLiteral("serial '%1' is ambiguous in inventory").arg(outputSerial);
        return nullptr;
    }
    if (!outputName.isEmpty()) {
        const DisplayInfo* match = nullptr;
        int matches = 0;
        for (const DisplayInfo& display : displays) {
            if (display.name == outputName) {
                match = &display;
                ++matches;
            }
        }
        if (matches == 1) {
            if (!match->serialNumber.isEmpty()) {
                *reason = QStringLiteral("window refers to output '%1' by name, but the inventory "
                                         "reports a serial; identity is ambiguous")
                              .arg(outputName);
                return nullptr;
            }
            return match;
        }
        if (matches == 0) {
            *reason = QStringLiteral("monitor '%1' missing from inventory").arg(outputName);
            return nullptr;
        }
        *reason = QStringLiteral("name '%1' is ambiguous in inventory").arg(outputName);
        return nullptr;
    }
    *reason = QStringLiteral("window without identifiable monitor");
    return nullptr;
}

struct CaptureBuildResult final {
    WindowLayout layout;
    QString error;
    bool ok = false;
};

[[nodiscard]] WindowRule buildCapturedRule(const WindowInfo& info, const DisplayInfo& display,
                                           QHash<QString, int>* nextOrdinal) {
    WindowRule rule;
    rule.selector.desktopFileName = info.desktopFileName;
    rule.selector.resourceClass = info.resourceClass;
    rule.selector.resourceName = info.resourceName;
    rule.selector.windowRole = info.windowRole;
    rule.selector.normalizedTitle = normalizeTitle(info.title);
    rule.selector.titleKey = titleKeyFor(rule.selector.normalizedTitle);
    rule.selector.outputName = display.name;
    rule.selector.outputSerial = display.serialNumber;
    rule.selector.normalWindow = info.normalWindow;
    rule.selector.transient = info.transient;
    rule.selector.ordinal = nextOrdinal->value(info.desktopFileName, 0);
    nextOrdinal->insert(info.desktopFileName, rule.selector.ordinal + 1);
    rule.x = info.geometry.x();
    rule.y = info.geometry.y();
    rule.width = info.geometry.width();
    rule.height = info.geometry.height();
    rule.desktop = info.desktop;
    rule.screen = info.screen;
    const bool hasStableIdentity =
        !rule.selector.desktopFileName.isEmpty() || !rule.selector.resourceClass.isEmpty() ||
        !rule.selector.resourceName.isEmpty() || !rule.selector.windowRole.isEmpty() ||
        !rule.selector.normalizedTitle.isEmpty() || !rule.selector.titleKey.isEmpty();
    const bool volatileId = info.id.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive);
    if (!hasStableIdentity && !volatileId) {
        rule.windowId = info.id;
        rule.selector.legacyWindowId = info.id;
    }
    return rule;
}

[[nodiscard]] CaptureBuildResult buildCapturedLayout(const QString& workspaceId,
                                                     const QList<WindowInfo>& windows,
                                                     const QList<DisplayInfo>& displays) {
    WindowLayout layout;
    layout.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    layout.workspaceId = workspaceId;
    layout.name = QStringLiteral("Captured layout");
    QHash<QString, int> nextOrdinal;
    for (const WindowInfo& info : windows) {
        if (!info.normalWindow || info.transient || info.id.isEmpty()) {
            continue;
        }
        QString associationReason;
        const DisplayInfo* display =
            findInventoryDisplay(displays, info.outputSerial, info.outputName, &associationReason);
        if (display == nullptr) {
            return {{},
                    QStringLiteral("Failed to capture windows: window '%1' has "
                                   "no identifiable monitor: "
                                   "%2; nothing was persisted.")
                        .arg(info.title.isEmpty() ? info.id : info.title, associationReason),
                    false};
        }
        layout.windows.append(buildCapturedRule(info, *display, &nextOrdinal));
    }
    return {layout, {}, true};
}

[[nodiscard]] LayoutProfile buildCapturedProfile(const QString& workspaceId,
                                                 const WindowLayout& layout,
                                                 const QList<DisplayInfo>& displays) {
    LayoutProfile profile;
    profile.workspaceId = workspaceId;
    profile.name = QStringLiteral("Captured layout");
    for (const DisplayInfo& display : displays) {
        profile.displays.append(snapshotFromDisplayInfo(display));
    }
    if (!profile.displays.isEmpty()) {
        const DisplaySnapshot& primary = profile.displays.constFirst();
        profile.outputKey = primary.name;
        profile.outputSerial = primary.serialNumber;
        profile.width = primary.width;
        profile.height = primary.height;
        profile.scalePercent = primary.scalePercent;
    }
    profile.rules = layout.windows;
    return profile;
}

struct ExistingProfileMatch final {
    bool ambiguous = false;
    std::optional<LayoutProfile> profile;
};

[[nodiscard]] ExistingProfileMatch findMatchingProfile(const QList<LayoutProfile>& existingProfiles,
                                                       const QList<DisplayInfo>& displays) {
    const QString captureKey = topologyKeyForDisplays(displays);
    QList<LayoutProfile> matching;
    for (const LayoutProfile& existing : existingProfiles) {
        if (topologyKeyForSnapshots(existing.displays) == captureKey) {
            matching.append(existing);
        }
    }
    if (matching.size() > 1) {
        return {true, std::nullopt};
    }
    if (matching.isEmpty()) {
        return {false, std::nullopt};
    }
    return {false, matching.first()};
}

[[nodiscard]] QString captureSaveStatus(const WindowLayout& layout, const LayoutProfile& profile,
                                        const QString& backendStatus, bool replacingRules,
                                        bool hadMatch) {
    QString statusMessage = QStringLiteral("Layout saved: %1 window(s), %2 monitor(s) "
                                           "[backend: %3]")
                                .arg(layout.windows.size())
                                .arg(profile.displays.size())
                                .arg(backendStatus);
    if (replacingRules) {
        statusMessage += QStringLiteral(" Profile '%1': existing rules replaced by recapture.")
                             .arg(profile.name);
    } else if (hadMatch) {
        statusMessage += QStringLiteral(" Profile '%1' updated.").arg(profile.name);
    } else {
        statusMessage += QStringLiteral(" Profile saved: %1.").arg(profile.name);
    }
    return statusMessage;
}

} // namespace

ActivationService::ActivationService(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                                     WindowManagerBackend* backend, QObject* parent)
    : QObject(parent), m_repository(repository), m_launcher(launcher), m_backend(backend),
      m_restoreTracker(new WindowStartupTracker(backend, this)) {}

QStringList ActivationService::preview(const QString& workspaceId) const {
    return previewLines(workspaceId, nullptr);
}

QStringList ActivationService::previewLines(const QString& workspaceId, bool* error) const {
    if (error != nullptr) {
        *error = false;
    }
    if (m_repository == nullptr) {
        if (error != nullptr) {
            *error = true;
        }
        return {QStringLiteral("Error: data service unavailable.")};
    }

    QString errorText;
    const QList<LaunchEntry> entries = m_repository->launchEntries(workspaceId, &errorText);
    if (!errorText.isEmpty()) {
        if (error != nullptr) {
            *error = true;
        }
        return {QStringLiteral("Error: %1").arg(errorText)};
    }

    QStringList lines;
    for (const LaunchEntry& entry : entries) {
        switch (kindOf(entry)) {
        case Kind::Application:
            lines.append(previewApplicationLines(entry));
            break;
        case Kind::File:
            lines.append(
                QStringLiteral("%1File: %2")
                    .arg(validLocalPath(entry.path) ? QString() : QStringLiteral("[missing] "),
                         entry.path));
            break;
        case Kind::Url:
            lines.append(QStringLiteral("URL: %1").arg(entry.path));
            break;
        case Kind::Invalid:
            lines.append(QStringLiteral("Unknown action: %1").arg(entry.type));
            break;
        }
    }
    return lines;
}

void ActivationService::activate(const QString& workspaceId,
                                 std::function<void(LaunchResult, int)> callback) {
    if (m_active) {
        if (callback) {
            callback(
                {LaunchStatus::Failed, QStringLiteral("An activation is already in progress.")},
                -1);
        }
        return;
    }
    if (m_repository == nullptr) {
        if (callback) {
            callback({LaunchStatus::Failed, QStringLiteral("Data service unavailable.")}, -1);
        }
        return;
    }

    m_callback = std::move(callback);
    QString error;
    m_entries = m_repository->launchEntries(workspaceId, &error);
    if (!error.isEmpty()) {
        const auto failed = m_callback;
        m_callback = {};
        if (failed) {
            failed({LaunchStatus::Failed, error}, -1);
        }
        m_entries.clear();
        m_currentWorkspaceId.clear();
        return;
    }

    m_currentWorkspaceId = workspaceId;
    m_index = 0;
    m_cancelled = false;
    m_resultList.clear();
    Q_EMIT resultListChanged();
    setActive(true);
    activateNext();
}

QStringList ActivationService::previewList() const {
    return m_previewList;
}

QStringList ActivationService::resultList() const {
    return m_resultList;
}

bool ActivationService::active() const {
    return m_active;
}

void ActivationService::showPreview(const QString& workspaceId) {
    bool error = false;
    const QStringList lines = previewLines(workspaceId, &error);
    QString status = QStringLiteral("ready");
    if (error) {
        status = QStringLiteral("error");
    } else if (lines.isEmpty()) {
        status = QStringLiteral("empty");
    }
    const bool listChanged = m_previewList != lines;
    if (listChanged) {
        m_previewList = lines;
    }
    m_previewStatus = std::move(status);
    Q_EMIT previewStatusChanged();
    if (listChanged) {
        Q_EMIT previewListChanged();
    }
}

QString ActivationService::previewStatus() const {
    return m_previewStatus;
}

QString ActivationService::backendId() const {
    return m_backendId;
}

QString ActivationService::compositor() const {
    return compositorName(m_compositor);
}

void ActivationService::setCompositor(Compositor compositor) {
    if (m_compositor == compositor) {
        return;
    }
    m_compositor = compositor;
    Q_EMIT backendStatusChanged();
}

QString ActivationService::backendStatus() const {
    return m_backendStatus;
}

QString ActivationService::backendMessage() const {
    return m_backendMessage;
}

QVariantList ActivationService::backendCapabilities() const {
    return m_backendCapabilities;
}

QString ActivationService::layoutStatus() const {
    return m_layoutStatus;
}

void ActivationService::setLayoutStatus(const QString& status) {
    if (m_layoutStatus == status) {
        return;
    }
    m_layoutStatus = status;
    Q_EMIT layoutStatusChanged();
}

void ActivationService::appendLayoutStatus(const QString& text) {
    setLayoutStatus(m_layoutStatus.isEmpty() ? text
                                             : QStringLiteral("%1 %2").arg(m_layoutStatus, text));
}

QString ActivationService::layoutBackendError(Capability capability) const {
    if (m_backend == nullptr) {
        return QStringLiteral("window backend unavailable");
    }
    if (m_backendStatus != QStringLiteral("supported")) {
        return QStringLiteral("backend is in state '%1'%2")
            .arg(m_backendStatus, m_backendMessage.isEmpty()
                                      ? QString()
                                      : QStringLiteral(": %1").arg(m_backendMessage));
    }
    if (!CompositorBackends::capabilities(m_compositor).contains(capability)) {
        return QStringLiteral("capability not validated for %1").arg(compositorName(m_compositor));
    }
    return {};
}

void ActivationService::finishCapture(const QString& workspaceId,
                                      const QList<DisplayInfo>& initialDisplays,
                                      const QList<WindowInfo>& capturedWindows,
                                      const QString& backendStatus) {
    const CaptureBuildResult built =
        buildCapturedLayout(workspaceId, capturedWindows, initialDisplays);
    if (!built.ok) {
        setLayoutStatus(built.error);
        return;
    }
    if (built.layout.windows.isEmpty()) {
        setLayoutStatus(QStringLiteral("Failed to capture windows [backend: %1]: "
                                       "no normal window observed; nothing was "
                                       "persisted.")
                            .arg(backendStatus));
        return;
    }

    LayoutProfile profile = buildCapturedProfile(workspaceId, built.layout, initialDisplays);

    QString error;
    const QList<LayoutProfile> existingProfiles = m_repository->profiles(workspaceId, &error);
    if (!error.isEmpty()) {
        setLayoutStatus(QStringLiteral("Failed to capture windows: %1").arg(error));
        return;
    }
    const ExistingProfileMatch match = findMatchingProfile(existingProfiles, initialDisplays);
    if (match.ambiguous) {
        setLayoutStatus(QStringLiteral("Failed to capture windows: ambiguous topology "
                                       "among existing profiles; nothing "
                                       "was persisted."));
        return;
    }
    const bool replacingRules = match.profile.has_value() && !match.profile->rules.isEmpty();
    if (!match.profile.has_value()) {
        profile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        profile.isDefault = std::none_of(existingProfiles.cbegin(), existingProfiles.cend(),
                                         [](const LayoutProfile& item) { return item.isDefault; });
    } else {
        profile.id = match.profile->id;
        profile.name = match.profile->name;
        profile.isDefault = match.profile->isDefault;
    }

    QString saveError;
    if (!m_repository->saveCapturedLayoutAndProfile(workspaceId, built.layout, profile,
                                                    &saveError)) {
        setLayoutStatus(QStringLiteral("Failed to save layout [backend: %1]: %2")
                            .arg(backendStatus, saveError.isEmpty()
                                                    ? QStringLiteral("unknown error")
                                                    : saveError));
        return;
    }

    setLayoutStatus(captureSaveStatus(built.layout, profile, backendStatus, replacingRules,
                                      match.profile.has_value()));
}

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void ActivationService::captureWorkspaceLayout(const QString& workspaceId) {
    const QString enumerateUnavailable = layoutBackendError(Capability::EnumerateWindows);
    if (!enumerateUnavailable.isEmpty()) {
        setLayoutStatus(QStringLiteral("Failed to capture windows: %1").arg(enumerateUnavailable));
        return;
    }
    const QString displaysUnavailable = layoutBackendError(Capability::IdentifyDisplays);
    if (!displaysUnavailable.isEmpty()) {
        setLayoutStatus(QStringLiteral("Failed to capture windows: %1").arg(displaysUnavailable));
        return;
    }
    if (m_repository == nullptr) {
        setLayoutStatus(QStringLiteral("Failed to capture windows: data service unavailable."));
        return;
    }

    m_layoutWorkspaceId = workspaceId;
    const quint64 requestId = ++m_layoutRequest;

    QPointer<ActivationService> guard(this);
    // reason: complex validation/dispatch flow; extracted helpers would obscure behavior
    // NOLINTNEXTLINE(readability-function-cognitive-complexity)
    m_backend->listDisplays([guard, this, workspaceId, requestId](const BackendResult& inventoryA) {
        if (!guard || requestId != m_layoutRequest || workspaceId != m_layoutWorkspaceId) {
            return;
        }
        const QString statusA = backendStatusName(inventoryA.status);
        if (inventoryA.status != CapabilityStatus::Supported) {
            setLayoutStatus(
                QStringLiteral("Failed to capture windows [backend: %1]: display inventory "
                               "unavailable: %2")
                    .arg(statusA, inventoryA.message.isEmpty() ? QStringLiteral("no backend detail")
                                                               : inventoryA.message));
            return;
        }
        QString inventoryReason;
        if (!isCompleteInventory(inventoryA.displays, &inventoryReason)) {
            setLayoutStatus(QStringLiteral("Failed to capture windows: %1").arg(inventoryReason));
            return;
        }

        m_backend->captureLayout([guard, this, workspaceId, requestId,
                                  initialDisplays =
                                      inventoryA.displays](const BackendResult& captured) {
            if (!guard || requestId != m_layoutRequest || workspaceId != m_layoutWorkspaceId) {
                return;
            }
            const QString status = backendStatusName(captured.status);
            if (captured.status != CapabilityStatus::Supported) {
                setLayoutStatus(QStringLiteral("Failed to capture windows [backend: %1]: %2")
                                    .arg(status, captured.message.isEmpty()
                                                     ? QStringLiteral("no backend detail")
                                                     : captured.message));
                return;
            }

            m_backend->listDisplays([guard, this, workspaceId, requestId, initialDisplays, captured,
                                     status](const BackendResult& inventoryB) {
                if (!guard || requestId != m_layoutRequest || workspaceId != m_layoutWorkspaceId) {
                    return;
                }
                const QString statusB = backendStatusName(inventoryB.status);
                if (inventoryB.status != CapabilityStatus::Supported) {
                    setLayoutStatus(
                        QStringLiteral("Failed to capture windows [backend: %1]: display inventory "
                                       "unavailable: %2")
                            .arg(statusB, inventoryB.message.isEmpty()
                                              ? QStringLiteral("no backend detail")
                                              : inventoryB.message));
                    return;
                }
                QString inventoryReasonB;
                if (!isCompleteInventory(inventoryB.displays, &inventoryReasonB)) {
                    setLayoutStatus(
                        QStringLiteral("Failed to capture windows: %1").arg(inventoryReasonB));
                    return;
                }
                if (!sameDisplayInventory(initialDisplays, inventoryB.displays)) {
                    setLayoutStatus(QStringLiteral("Failed to capture windows: display inventory "
                                                   "changed during capture; "
                                                   "nothing was persisted."));
                    return;
                }

                finishCapture(workspaceId, initialDisplays, captured.windows, status);
            });
        });
    });
}

void ActivationService::restoreWorkspaceLayout(const QString& workspaceId) {
    restoreProfileWorkspace(workspaceId, {}, false);
}

void ActivationService::restoreWorkspaceLayoutForProfile(const QString& workspaceId,
                                                         const QString& profileId) {
    restoreProfileWorkspace(workspaceId, profileId, false);
}

void ActivationService::setRestoreTimeoutMs(int timeoutMs) {
    m_restoreTimeoutMs = std::max(1, timeoutMs);
}

void ActivationService::setLayoutProgress(const QString& progress) {
    if (m_layoutProgress == progress) {
        return;
    }
    m_layoutProgress = progress;
    Q_EMIT layoutProgressChanged();
}

QString ActivationService::layoutProgress() const {
    return m_layoutProgress;
}

QVariantMap ActivationService::profileCompatibilities() const {
    return m_profileCompatibilities;
}

QString ActivationService::profileCompatibilityError() const {
    return m_profileCompatibilityError;
}

void ActivationService::refreshProfileCompatibilities(const QString& workspaceId) {
    m_profileCompatibilityWorkspaceId = workspaceId;
    const quint64 requestId = ++m_profileCompatibilityRequest;

    const auto setError = [this](const QString& message) {
        m_profileCompatibilities.clear();
        m_profileCompatibilityError = message;
        Q_EMIT profileCompatibilitiesChanged();
    };

    if (m_repository == nullptr) {
        setError(QStringLiteral("data service unavailable"));
        return;
    }

    QString error;
    const QList<LayoutProfile> profiles = m_repository->profiles(workspaceId, &error);
    if (!error.isEmpty()) {
        setError(QStringLiteral("Failed to load profiles: %1").arg(error));
        return;
    }

    if (m_backend == nullptr) {
        QVariantMap result;
        for (const LayoutProfile& profile : profiles) {
            result.insert(profile.id,
                          QVariantMap{
                              {QStringLiteral("compatible"), false},
                              {QStringLiteral("reasons"),
                               QStringList{QStringLiteral("window backend unavailable")}},
                              {QStringLiteral("issues"), QVariantList{}},
                          });
        }
        m_profileCompatibilityError.clear();
        m_profileCompatibilities = result;
        Q_EMIT profileCompatibilitiesChanged();
        return;
    }

    QPointer<ActivationService> guard(this);
    m_backend->listDisplays([guard, this, workspaceId, requestId,
                             profiles](const BackendResult& backendResult) {
        if (!guard || requestId != m_profileCompatibilityRequest ||
            workspaceId != m_profileCompatibilityWorkspaceId) {
            return;
        }
        if (backendResult.status != CapabilityStatus::Supported) {
            const QString detail = backendResult.message.isEmpty()
                                       ? QStringLiteral("display inventory unavailable")
                                       : backendResult.message;
            QVariantMap result;
            for (const LayoutProfile& profile : profiles) {
                result.insert(profile.id, QVariantMap{
                                              {QStringLiteral("compatible"), false},
                                              {QStringLiteral("reasons"), QStringList{detail}},
                                              {QStringLiteral("issues"), QVariantList{}},
                                          });
            }
            m_profileCompatibilityError = detail;
            m_profileCompatibilities = result;
            Q_EMIT profileCompatibilitiesChanged();
            return;
        }

        const int desktopCount =
            backendResult.displays.isEmpty() ? 0 : backendResult.displays.constFirst().desktopCount;
        QVariantMap result;
        for (const LayoutProfile& profile : profiles) {
            const LayoutCompatibilityResult compatibility =
                LayoutCompatibility::check(profile, backendResult.displays, desktopCount);
            QStringList reasons;
            QVariantList issues;
            for (const LayoutCompatibilityIssue& issue : compatibility.issues) {
                reasons.append(issue.message);
                issues.append(QVariantMap{
                    {QStringLiteral("reason"), static_cast<int>(issue.reason)},
                    {QStringLiteral("message"), issue.message},
                });
            }
            result.insert(profile.id, QVariantMap{
                                          {QStringLiteral("compatible"), compatibility.compatible},
                                          {QStringLiteral("reasons"), reasons},
                                          {QStringLiteral("issues"), issues},
                                      });
        }
        m_profileCompatibilityError.clear();
        m_profileCompatibilities = result;
        Q_EMIT profileCompatibilitiesChanged();
    });
}

void ActivationService::stopRestoreTracking(bool reportCancellation) {
    const bool wasPending = m_restorePending;
    m_restorePending = false;
    if (wasPending && reportCancellation) {
        m_restoreTracker->cancel(); // Emits 'finished' with the "cancelled" reason.
    }
    m_restoreTracker->disconnect(this);
    if (!reportCancellation) {
        // start() would cancel the previous cycle after connecting the new 'finished':
        // cancel now, with no handler, so we do not fake a "restore cancelled".
        m_restoreTracker->cancel();
    }
    setLayoutProgress({});
}

void ActivationService::applyRestoredLayout(const WindowLayout& layout, quint64 requestId,
                                            const std::function<void(const QString&)>& report) {
    QPointer<ActivationService> guard(this);
    m_backend->restoreLayout(layout,
                             [guard, this, report, layout, requestId](const BackendResult& result) {
                                 if (!guard || requestId != m_layoutRequest) {
                                     return;
                                 }
                                 reportRestoreBackend(layout, report, result);
                             });
}

void ActivationService::applyLayoutRestore(const WindowLayout& layout,
                                           const QList<UserMatchRule>& userRules, quint64 requestId,
                                           const std::function<void(const QString&)>& report) {
    // Legacy layouts only know the windowId: keep the direct behavior.
    bool allLegacy = true;
    QList<WindowSelector> selectors;
    selectors.reserve(layout.windows.size());
    for (const WindowRule& rule : layout.windows) {
        if (!legacyOnly(rule.selector)) {
            allLegacy = false;
        }
        selectors.append(rule.selector);
    }
    if (allLegacy) {
        applyRestoredLayout(layout, requestId, report);
        return;
    }

    const auto onFinished = [this, report, layout, requestId](bool success, const QString& message,
                                                              const QList<WindowMatch>& matches) {
        if (requestId != m_layoutRequest) {
            return;
        }
        m_restorePending = false;
        setLayoutProgress({});
        if (!success) {
            report(QStringLiteral("Failed to restore windows: %1")
                       .arg(message == QStringLiteral("cancelled")
                                ? QStringLiteral("restore cancelled")
                                : unresolvedDetail(message, matches, layout)));
            return;
        }
        WindowLayout resolved = layout;
        for (const WindowMatch& match : matches) {
            if (!strongEnough(match.confidence) || match.matchedWindowId.isEmpty() ||
                match.ruleIndex < 0 || match.ruleIndex >= resolved.windows.size()) {
                report(QStringLiteral("Failed to restore windows: incomplete match."));
                return;
            }
            WindowRule resolvedRule = resolved.windows.at(match.ruleIndex);
            resolvedRule.windowId = match.matchedWindowId;
            resolved.windows.replace(match.ruleIndex, resolvedRule);
        }
        applyRestoredLayout(resolved, requestId, report);
    };

    QObject::connect(m_restoreTracker, &WindowStartupTracker::progress, this,
                     [this, requestId](int matched, int total) {
                         if (requestId != m_layoutRequest) {
                             return;
                         }
                         setLayoutProgress(
                             QStringLiteral("Windows: %1/%2").arg(matched).arg(total));
                     });
    QObject::connect(m_restoreTracker, &WindowStartupTracker::finished, this, onFinished);
    m_restorePending = true;
    m_restoreTracker->start(selectors, m_restoreTimeoutMs, userRules);
}

void ActivationService::restoreLayoutForWorkspace(const QString& workspaceId, bool appendResult) {
    m_layoutWorkspaceId = workspaceId;
    const quint64 requestId = ++m_layoutRequest;

    const auto report = [this, appendResult, requestId](const QString& message) {
        if (requestId != m_layoutRequest) {
            return;
        }
        setLayoutStatus(message);
        if (appendResult) {
            m_resultList.append(message);
            Q_EMIT resultListChanged();
        }
    };

    stopRestoreTracking(false);
    setLayoutStatus({});

    const QString unavailable = layoutBackendError(Capability::MoveResizeWindows);
    if (!unavailable.isEmpty()) {
        report(QStringLiteral("Failed to restore windows: %1").arg(unavailable));
        return;
    }
    if (m_repository == nullptr) {
        report(QStringLiteral("Failed to restore windows: data service unavailable."));
        return;
    }

    QString error;
    const std::optional<WindowLayout> layout = m_repository->windowLayout(workspaceId, &error);
    if (!error.isEmpty()) {
        report(QStringLiteral("Failed to restore windows: %1").arg(error));
        return;
    }
    if (!layout.has_value()) {
        report(QStringLiteral("Failed to restore windows: no saved layout exists."));
        return;
    }
    if (layout->windows.isEmpty()) {
        report(QStringLiteral("Failed to restore windows: no saved windows exist."));
        return;
    }

    applyLayoutRestore(*layout, {}, requestId, report);
}

void ActivationService::restoreProfileWorkspace(const QString& workspaceId,
                                                const QString& profileId, bool appendResult) {
    stopRestoreTracking(false);
    setLayoutStatus({});

    m_layoutWorkspaceId = workspaceId;
    const quint64 requestId = ++m_layoutRequest;

    const auto report = [this, appendResult, requestId](const QString& message) {
        if (requestId != m_layoutRequest) {
            return;
        }
        setLayoutStatus(message);
        if (appendResult) {
            m_resultList.append(message);
            Q_EMIT resultListChanged();
        }
    };

    const QString unavailable = layoutBackendError(Capability::IdentifyDisplays);
    if (!unavailable.isEmpty()) {
        report(QStringLiteral("Failed to restore windows: %1").arg(unavailable));
        return;
    }
    const QString moveUnavailable = layoutBackendError(Capability::MoveResizeWindows);
    if (!moveUnavailable.isEmpty()) {
        report(QStringLiteral("Failed to restore windows: %1").arg(moveUnavailable));
        return;
    }
    if (m_repository == nullptr) {
        report(QStringLiteral("Failed to restore windows: data service unavailable."));
        return;
    }

    QString error;
    const QList<LayoutProfile> profiles = m_repository->profiles(workspaceId, &error);
    if (!error.isEmpty()) {
        report(QStringLiteral("Failed to restore windows: %1").arg(error));
        return;
    }
    if (profiles.isEmpty()) {
        // Without profiles, legacy layouts continue to restore through the legacy path.
        restoreLayoutForWorkspace(workspaceId, appendResult);
        return;
    }
    const auto found = std::find_if(
        profiles.cbegin(), profiles.cend(),
        [&profileId](const LayoutProfile& profile) { return profile.id == profileId; });
    if (!profileId.isEmpty() && found == profiles.cend()) {
        report(QStringLiteral("Failed to restore windows: profile '%1' does not exist.")
                   .arg(profileId));
        return;
    }

    const LayoutProfile manualProfile = profileId.isEmpty() ? LayoutProfile{} : *found;
    QPointer<ActivationService> guard(this);
    m_backend->listDisplays([guard, this, workspaceId, requestId, profileId, profiles,
                             manualProfile, report](const BackendResult& result) {
        if (!guard || requestId != m_layoutRequest || workspaceId != m_layoutWorkspaceId) {
            return;
        }
        if (result.status != CapabilityStatus::Supported || result.displays.isEmpty()) {
            const QString detail =
                result.message.isEmpty() ? QString() : QStringLiteral(": %1").arg(result.message);
            report(QStringLiteral("Failed to restore windows: display inventory unavailable%1.")
                       .arg(detail));
            return;
        }
        // The compositor reports a single global desktopCount, not one copy per profile.
        const int desktopCount = result.displays.constFirst().desktopCount;
        const RestoreResolution resolved = resolveRestoreProfile(
            profiles, manualProfile, !profileId.isEmpty(), result.displays, desktopCount);
        if (!resolved.ok) {
            report(QStringLiteral("Failed to restore windows: %1").arg(resolved.error));
            return;
        }
        QString userRuleError;
        const QList<UserMatchRule> userRules = m_repository->userRules(workspaceId, &userRuleError);
        if (!userRuleError.isEmpty()) {
            report(QStringLiteral("Failed to restore windows: %1").arg(userRuleError));
            return;
        }
        applyLayoutRestore(resolved.layout, userRules, requestId, report);
    });
}

void ActivationService::refreshBackendStatus() {
    // A1: only capabilities that are announceable/validated by policy may be exposed.
    const QSet<Capability> announced = CompositorBackends::capabilities(m_compositor);
    QString backendId = compositorName(m_compositor);
    if (!announced.isEmpty()) {
        backendId = m_backend == nullptr ? QStringLiteral("unavailable") : m_backend->backendId();
    }
    m_backendId = std::move(backendId);
    setBackendState(QStringLiteral("checking"), {}, {});
    if (announced.isEmpty()) {
        // Without a validated backend no window action is started.
        setBackendState(
            QStringLiteral("unsupported"),
            QStringLiteral("Compositor %1 detected; no validated backend — capabilities to verify.")
                .arg(compositorName(m_compositor)),
            {});
        return;
    }
    if (m_backend == nullptr) {
        setBackendState(QStringLiteral("unavailable"),
                        QStringLiteral("No window backend available."), {});
        return;
    }
    QPointer<ActivationService> guard(this);
    m_backend->initialize([guard, this, announced](CapabilityStatus status) {
        if (!guard) {
            return;
        }
        QVariantList entries;
        // Explicit intersection: backend->capabilities() never promotes on its own.
        const QSet<Capability> supported = status == CapabilityStatus::Supported
                                               ? m_backend->capabilities() & announced
                                               : QSet<Capability>{};
        for (Capability capability : kKnownCapabilities) {
            entries.append(QVariantMap{
                {QStringLiteral("name"), capabilityName(capability)},
                {QStringLiteral("supported"), supported.contains(capability)},
            });
        }
        const QString message =
            status == CapabilityStatus::Supported ? QString() : m_backend->lastError();
        setBackendState(backendStatusName(status), message, entries);
    });
}

void ActivationService::setBackendState(const QString& status, const QString& message,
                                        const QVariantList& capabilities) {
    if (m_backendStatus == status && m_backendMessage == message &&
        m_backendCapabilities == capabilities) {
        return;
    }
    m_backendStatus = status;
    m_backendMessage = message;
    m_backendCapabilities = capabilities;
    Q_EMIT backendStatusChanged();
}

void ActivationService::activateWorkspace(const QString& workspaceId) {
    activate(workspaceId, {});
}

void ActivationService::cancelActivation() {
    stopRestoreTracking(true);
    if (!m_active) {
        return;
    }
    m_cancelled = true;
    if (m_launcher != nullptr) {
        m_launcher->cancel(); // The backend may respond synchronously.
    }
    setActive(false);
    m_entries.clear();
    m_currentWorkspaceId.clear();
    m_callback = {};
}

LaunchResult ActivationService::openTarget(const LaunchEntry& entry) {
    const Kind kind = kindOf(entry);
    if (kind == Kind::File) {
        if (!validLocalPath(entry.path)) {
            return {
                LaunchStatus::Failed,
                QStringLiteral("The specified file or folder does not exist: %1").arg(entry.path)};
        }
        const QUrl url = QUrl::fromLocalFile(QFileInfo(entry.path).absoluteFilePath());
        return QDesktopServices::openUrl(url)
                   ? LaunchResult{LaunchStatus::Launched, QStringLiteral("File opened.")}
                   : LaunchResult{LaunchStatus::Failed, QStringLiteral("Could not open the file.")};
    }
    if (kind == Kind::Url) {
        const QUrl url(entry.path, QUrl::TolerantMode);
        const QString scheme = url.scheme();
        if (!url.isValid() ||
            (scheme != QStringLiteral("http") && scheme != QStringLiteral("https") &&
             scheme != QStringLiteral("mailto") && scheme != QStringLiteral("file"))) {
            return {LaunchStatus::InvalidEntry,
                    QStringLiteral("The specified URL is not supported.")};
        }
        if (scheme == u"file" && !validLocalPath(url.toLocalFile())) {
            return {LaunchStatus::Failed,
                    QStringLiteral("The file specified in the URL does not exist.")};
        }
        return QDesktopServices::openUrl(url)
                   ? LaunchResult{LaunchStatus::Launched, QStringLiteral("URL opened.")}
                   : LaunchResult{LaunchStatus::Failed, QStringLiteral("Could not open the URL.")};
    }
    return {LaunchStatus::InvalidEntry, QStringLiteral("Unknown action type.")};
}

void ActivationService::activateNext() {
    if (!m_active || m_cancelled || m_index >= m_entries.size()) {
        const QString workspaceId = m_currentWorkspaceId;
        m_currentWorkspaceId.clear();
        setActive(false);
        m_entries.clear();
        m_callback = {};
        if (!m_cancelled && !workspaceId.isEmpty()) {
            // Activation never picks profiles manually and never interrupts the flow with a dialog.
            restoreProfileWorkspace(workspaceId, {}, true);
        }
        return;
    }

    const LaunchEntry current = m_entries.at(m_index);
    const int index = m_index;
    switch (kindOf(current)) {
    case Kind::Application:
        if (m_launcher == nullptr) {
            handleResult(index,
                         {LaunchStatus::MissingApplication, QStringLiteral("No launch backend.")});
        } else {
            QPointer<ActivationService> guard(this);
            m_launcher->launch(current, [guard, index](const LaunchResult& result) {
                if (!guard) {
                    return;
                }
                guard->handleResult(index, result);
            });
        }
        break;
    case Kind::File:
    case Kind::Url:
        handleResult(index, openTarget(current));
        break;
    case Kind::Invalid:
        handleResult(index, {LaunchStatus::InvalidEntry, QStringLiteral("Unknown action type.")});
        break;
    }
}

void ActivationService::handleResult(int index, const LaunchResult& result) {
    if (!m_active || index != m_index) {
        return;
    }
    m_resultList.append(QStringLiteral("%1: %2").arg(statusText(result.status), result.message));
    Q_EMIT resultListChanged();
    if (m_callback) {
        m_callback(result, index);
    }
    if (m_cancelled) {
        setActive(false);
        m_entries.clear();
        m_callback = {};
        return;
    }
    ++m_index;
    QTimer::singleShot(0, this, [this] { activateNext(); });
}

void ActivationService::setActive(bool value) {
    if (m_active == value) {
        return;
    }
    m_active = value;
    Q_EMIT activeChanged();
}
