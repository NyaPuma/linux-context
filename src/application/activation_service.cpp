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
#include <cmath>
#include <optional>

namespace {

enum class Kind { Application, File, Url, Invalid };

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
        return QStringLiteral("Iniciado");
    case LaunchStatus::MissingApplication:
        return QStringLiteral("Aplicação em falta");
    case LaunchStatus::InvalidEntry:
        return QStringLiteral("Entrada inválida");
    case LaunchStatus::Failed:
        return QStringLiteral("Falha");
    case LaunchStatus::Cancelled:
        return QStringLiteral("Cancelado");
    case LaunchStatus::TimedOut:
        return QStringLiteral("Tempo esgotado");
    }
    return QStringLiteral("Falha");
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
        return QStringLiteral("Enumerar janelas");
    case Capability::MoveResizeWindows:
        return QStringLiteral("Mover e redimensionar janelas");
    case Capability::SwitchVirtualDesktop:
        return QStringLiteral("Trocar de área de trabalho");
    case Capability::MoveWindowBetweenDesktops:
        return QStringLiteral("Mover janela entre áreas de trabalho");
    case Capability::IdentifyDisplays:
        return QStringLiteral("Identificar ecrãs");
    }
    return QStringLiteral("Capacidade desconhecida");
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
        return QStringLiteral("não identificado");
    }
    return QStringLiteral("não identificado");
}

constexpr Capability kKnownCapabilities[] = {
    Capability::EnumerateWindows, Capability::MoveResizeWindows, Capability::SwitchVirtualDesktop,
    Capability::MoveWindowBetweenDesktops, Capability::IdentifyDisplays};

[[nodiscard]] bool strongEnough(MatchConfidence confidence) {
    return confidence == MatchConfidence::High || confidence == MatchConfidence::Exact;
}

// Um layout sem pistas estáveis usa apenas o windowId da sessão original.
[[nodiscard]] bool legacyOnly(const WindowSelector& selector) {
    return !selector.legacyWindowId.isEmpty() && selector.desktopFileName.isEmpty() &&
           selector.resourceClass.isEmpty() && selector.resourceName.isEmpty() &&
           selector.windowRole.isEmpty() && selector.normalizedTitle.isEmpty() &&
           selector.titleKey.isEmpty() && selector.outputName.isEmpty() &&
           selector.outputSerial.isEmpty();
}

[[nodiscard]] QString selectorLabel(const WindowSelector& selector, int index) {
    // Uma janela antiga passa a ter novo windowId: o ID legado é a pista menos útil no erro.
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
        report(QStringLiteral("Falha ao repor janelas [backend: %1]: %2")
                   .arg(status, result.message.isEmpty() ? QStringLiteral("sem detalhe do backend")
                                                         : result.message));
        return;
    }
    report(QStringLiteral("Disposição reposta: %1 janela(s) [backend: %2]")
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

[[nodiscard]] RemapResult remapProfileRules(const LayoutProfile& profile,
                                            const QList<DisplayInfo>& displays) {
    const QList<DisplaySnapshot> savedDisplays = normalizedProfileDisplays(profile);
    if (savedDisplays.isEmpty()) {
        return {false, QStringLiteral("topologia do perfil indisponível"), {}};
    }

    struct Mapping final {
        int actualIndex = -1;
        int deltaX = 0;
        int deltaY = 0;
        bool applyDelta = false;
    };
    QHash<QString, Mapping> bySerial;
    QHash<QString, Mapping> byName;
    QSet<QString> ambiguousNames;
    for (const DisplaySnapshot& saved : savedDisplays) {
        const int actualIndex = findActualDisplayIndex(displays, saved);
        if (actualIndex < 0 || actualIndex >= displays.size()) {
            const QString label = !saved.serialNumber.isEmpty()
                                      ? QStringLiteral("serial %1").arg(saved.serialNumber)
                                      : saved.name;
            return {
                false, QStringLiteral("saída '%1' ausente do inventário actual").arg(label), {}};
        }
        const DisplayInfo& actual = displays.at(actualIndex);
        Mapping mapping;
        mapping.actualIndex = actualIndex;
        mapping.applyDelta = saved.hasLogicalOrigin && actual.hasLogicalOrigin;
        if (mapping.applyDelta) {
            mapping.deltaX = actual.logicalOriginX - saved.logicalOriginX;
            mapping.deltaY = actual.logicalOriginY - saved.logicalOriginY;
        }
        if (!saved.serialNumber.isEmpty()) {
            bySerial.insert(saved.serialNumber, mapping);
        }
        if (!saved.name.isEmpty()) {
            if (ambiguousNames.contains(saved.name) || byName.contains(saved.name)) {
                byName.remove(saved.name);
                ambiguousNames.insert(saved.name);
            } else {
                byName.insert(saved.name, mapping);
            }
        }
    }

    QList<WindowRule> remapped;
    remapped.reserve(profile.rules.size());
    for (int i = 0; i < profile.rules.size(); ++i) {
        const WindowRule& source = profile.rules.at(i);
        const QString& serial = source.selector.outputSerial;
        const QString& name = source.selector.outputName;
        const Mapping* mapping = nullptr;
        if (!serial.isEmpty()) {
            const auto it = bySerial.constFind(serial);
            if (it != bySerial.constEnd()) {
                mapping = &it.value();
            }
        } else if (!name.isEmpty()) {
            if (ambiguousNames.contains(name)) {
                return {false,
                        QStringLiteral("regra %1 referencia saída ambígua: %2").arg(i).arg(name),
                        {}};
            }
            const auto it = byName.constFind(name);
            if (it != byName.constEnd()) {
                mapping = &it.value();
            }
        }
        if (mapping == nullptr) {
            return {false,
                    QStringLiteral("regra %1 referencia saída fora da topologia do perfil").arg(i),
                    {}};
        }
        if (mapping->actualIndex < 0 || mapping->actualIndex >= displays.size()) {
            return {false, QStringLiteral("mapeamento de monitor inválido"), {}};
        }
        const DisplayInfo& actual = displays.at(mapping->actualIndex);
        WindowRule rule = source;
        if (mapping->applyDelta) {
            rule.x = source.x + mapping->deltaX;
            rule.y = source.y + mapping->deltaY;
        }
        rule.screen = mapping->actualIndex;
        rule.selector.outputName = actual.name;
        rule.selector.outputSerial = actual.serialNumber;

        if (rule.width <= 0 || rule.height <= 0) {
            return {false,
                    QStringLiteral("regra %1 com geometria inválida após transformação").arg(i),
                    {}};
        }
        // Fail closed on obviously invalid transformed geometry. Absolute coords may be negative
        // in multi-monitor layouts, so only reject extreme overflow relative to actual display.
        const long long maxAbs = 1'000'000LL;
        if (std::abs(static_cast<long long>(rule.x)) > maxAbs ||
            std::abs(static_cast<long long>(rule.y)) > maxAbs) {
            return {false,
                    QStringLiteral("regra %1 com coordenadas inválidas após transformação").arg(i),
                    {}};
        }
        remapped.append(rule);
    }

    return {true, {}, remapped};
}

// Nada é escolhido ao acaso: perfis incompatíveis ficam de fora e a ambiguidade falha fechada.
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
        *reason = QStringLiteral("nenhum perfil compatível (%1)")
                      .arg(rejected.join(QStringLiteral(" | ")));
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
        *reason =
            QStringLiteral("selecção ambígua entre %1 perfis compatíveis").arg(compatible.size());
        return std::nullopt;
    }
    return compatible.first();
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
            const QString appIdentity =
                !selector.desktopFileName.isEmpty()
                    ? selector.desktopFileName
                    : (!selector.resourceClass.isEmpty() ? selector.resourceClass : label);
            unresolved.append(QStringLiteral("Aplicação em falta: %1").arg(appIdentity));
        } else if (match.reason == QStringLiteral("ambiguous")) {
            unresolved.append(QStringLiteral("Correspondência ambígua: %1").arg(label));
        } else {
            unresolved.append(QStringLiteral("Janela em falta: %1").arg(label));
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
        *reason = QStringLiteral("inventário de ecrãs vazio");
        return false;
    }
    QSet<QString> identities;
    for (const DisplayInfo& display : displays) {
        const QString identity = canonicalMonitorIdentity(display.serialNumber, display.name);
        if (identity.isEmpty()) {
            *reason = QStringLiteral("monitor sem identidade no inventário");
            return false;
        }
        if (identities.contains(identity)) {
            *reason =
                QStringLiteral("identidade de monitor duplicada no inventário: %1").arg(identity);
            return false;
        }
        identities.insert(identity);
        if (display.width <= 0 || display.height <= 0 || display.scale <= 0.0) {
            *reason = QStringLiteral("geometria/escala inválida no monitor %1").arg(identity);
            return false;
        }
        if (!display.hasLogicalOrigin) {
            *reason = QStringLiteral("origem lógica ausente no monitor %1").arg(identity);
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
                QStringLiteral("monitor com serial '%1' ausente do inventário").arg(outputSerial);
            return nullptr;
        }
        *reason = QStringLiteral("serial '%1' ambíguo no inventário").arg(outputSerial);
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
                *reason = QStringLiteral(
                              "janela refere saída '%1' por nome, mas o inventário reporta serial; "
                              "identidade ambígua")
                              .arg(outputName);
                return nullptr;
            }
            return match;
        }
        if (matches == 0) {
            *reason = QStringLiteral("monitor '%1' ausente do inventário").arg(outputName);
            return nullptr;
        }
        *reason = QStringLiteral("nome '%1' ambíguo no inventário").arg(outputName);
        return nullptr;
    }
    *reason = QStringLiteral("janela sem monitor identificável");
    return nullptr;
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
    QStringList lines;
    if (error != nullptr) {
        *error = false;
    }
    if (m_repository == nullptr) {
        if (error != nullptr) {
            *error = true;
        }
        return {QStringLiteral("Erro: serviço de dados indisponível.")};
    }

    QString errorText;
    const QList<LaunchEntry> entries = m_repository->launchEntries(workspaceId, &errorText);
    if (!errorText.isEmpty()) {
        if (error != nullptr) {
            *error = true;
        }
        return {QStringLiteral("Erro: %1").arg(errorText)};
    }

    for (const LaunchEntry& entry : entries) {
        switch (kindOf(entry)) {
        case Kind::Application: {
            const auto application = XdgDesktopEntry::find(entry.desktopId);
            if (!application.has_value()) {
                lines.append(QStringLiteral("Aplicação em falta: %1").arg(entry.desktopId));
            } else if (!application->error.isEmpty()) {
                lines.append(QStringLiteral("Aplicação inválida: %1").arg(entry.desktopId));
            } else if (application->tryExecMissing) {
                lines.append(QStringLiteral("Aplicação indisponível: %1").arg(entry.desktopId));
            } else {
                QString commandError;
                const auto command = buildLaunchCommand(*application, entry, &commandError);
                if (!command.has_value()) {
                    lines.append(QStringLiteral("Acção inválida: %1").arg(commandError));
                    break;
                }
                const QString name =
                    application->name.isEmpty() ? application->desktopId : application->name;
                lines.append(QStringLiteral("Aplicação: %1 (%2)").arg(name, entry.desktopId));
                lines.append(QStringLiteral("Executável: %1").arg(command->program));
                lines.append(QStringLiteral("Argumentos: %1")
                                 .arg(command->arguments.isEmpty()
                                          ? QStringLiteral("(nenhum)")
                                          : command->arguments.join(u' ')));
                lines.append(QStringLiteral("Directório de trabalho: %1")
                                 .arg(command->workingDirectory.isEmpty()
                                          ? QStringLiteral("(por omissão)")
                                          : command->workingDirectory));
            }
            break;
        }
        case Kind::File:
            lines.append(
                QStringLiteral("%1Ficheiro: %2")
                    .arg(validLocalPath(entry.path) ? QString() : QStringLiteral("[em falta] "),
                         entry.path));
            break;
        case Kind::Url:
            lines.append(QStringLiteral("URL: %1").arg(entry.path));
            break;
        case Kind::Invalid:
            lines.append(QStringLiteral("Acção desconhecida: %1").arg(entry.type));
            break;
        }
    }
    return lines;
}

void ActivationService::activate(const QString& workspaceId,
                                 std::function<void(LaunchResult, int)> callback) {
    if (m_active) {
        if (callback) {
            callback({LaunchStatus::Failed, QStringLiteral("Já existe uma activação em curso.")},
                     -1);
        }
        return;
    }
    if (m_repository == nullptr) {
        if (callback) {
            callback({LaunchStatus::Failed, QStringLiteral("Serviço de dados indisponível.")}, -1);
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
    const QString status = error             ? QStringLiteral("error")
                           : lines.isEmpty() ? QStringLiteral("empty")
                                             : QStringLiteral("ready");
    const bool listChanged = m_previewList != lines;
    if (listChanged) {
        m_previewList = lines;
    }
    m_previewStatus = status;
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
        return QStringLiteral("backend de janelas indisponível");
    }
    if (m_backendStatus != QStringLiteral("supported")) {
        return QStringLiteral("backend em estado '%1'%2")
            .arg(m_backendStatus, m_backendMessage.isEmpty()
                                      ? QString()
                                      : QStringLiteral(": %1").arg(m_backendMessage));
    }
    if (!CompositorBackends::capabilities(m_compositor).contains(capability)) {
        return QStringLiteral("capacidade não validada para %1").arg(compositorName(m_compositor));
    }
    return {};
}

void ActivationService::captureWorkspaceLayout(const QString& workspaceId) {
    const QString enumerateUnavailable = layoutBackendError(Capability::EnumerateWindows);
    if (!enumerateUnavailable.isEmpty()) {
        setLayoutStatus(QStringLiteral("Falha ao capturar janelas: %1").arg(enumerateUnavailable));
        return;
    }
    const QString displaysUnavailable = layoutBackendError(Capability::IdentifyDisplays);
    if (!displaysUnavailable.isEmpty()) {
        setLayoutStatus(QStringLiteral("Falha ao capturar janelas: %1").arg(displaysUnavailable));
        return;
    }
    if (m_repository == nullptr) {
        setLayoutStatus(
            QStringLiteral("Falha ao capturar janelas: serviço de dados indisponível."));
        return;
    }

    QPointer<ActivationService> guard(this);
    m_backend->listDisplays([guard, this, workspaceId](BackendResult inventoryA) {
        if (!guard) {
            return;
        }
        const QString statusA = backendStatusName(inventoryA.status);
        if (inventoryA.status != CapabilityStatus::Supported) {
            setLayoutStatus(
                QStringLiteral("Falha ao capturar janelas [backend: %1]: inventário de ecrãs "
                               "indisponível: %2")
                    .arg(statusA, inventoryA.message.isEmpty()
                                      ? QStringLiteral("sem detalhe do backend")
                                      : inventoryA.message));
            return;
        }
        QString inventoryReason;
        if (!isCompleteInventory(inventoryA.displays, &inventoryReason)) {
            setLayoutStatus(QStringLiteral("Falha ao capturar janelas: %1").arg(inventoryReason));
            return;
        }

        m_backend->captureLayout([guard, this, workspaceId,
                                  initialDisplays = inventoryA.displays](BackendResult captured) {
            if (!guard) {
                return;
            }
            const QString status = backendStatusName(captured.status);
            if (captured.status != CapabilityStatus::Supported) {
                setLayoutStatus(QStringLiteral("Falha ao capturar janelas [backend: %1]: %2")
                                    .arg(status, captured.message.isEmpty()
                                                     ? QStringLiteral("sem detalhe do backend")
                                                     : captured.message));
                return;
            }

            m_backend->listDisplays([guard, this, workspaceId, initialDisplays, captured,
                                     status](BackendResult inventoryB) {
                if (!guard) {
                    return;
                }
                const QString statusB = backendStatusName(inventoryB.status);
                if (inventoryB.status != CapabilityStatus::Supported) {
                    setLayoutStatus(
                        QStringLiteral(
                            "Falha ao capturar janelas [backend: %1]: inventário de ecrãs "
                            "indisponível: %2")
                            .arg(statusB, inventoryB.message.isEmpty()
                                              ? QStringLiteral("sem detalhe do backend")
                                              : inventoryB.message));
                    return;
                }
                QString inventoryReasonB;
                if (!isCompleteInventory(inventoryB.displays, &inventoryReasonB)) {
                    setLayoutStatus(
                        QStringLiteral("Falha ao capturar janelas: %1").arg(inventoryReasonB));
                    return;
                }
                if (!sameDisplayInventory(initialDisplays, inventoryB.displays)) {
                    setLayoutStatus(QStringLiteral("Falha ao capturar janelas: inventário de ecrãs "
                                                   "alterado durante a captura; "
                                                   "nada foi persistido."));
                    return;
                }

                WindowLayout layout;
                layout.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                layout.workspaceId = workspaceId;
                layout.name = QStringLiteral("Disposição capturada");
                QHash<QString, int> nextOrdinal;
                for (const WindowInfo& info : captured.windows) {
                    if (!info.normalWindow || info.transient || info.id.isEmpty()) {
                        continue;
                    }
                    QString associationReason;
                    const DisplayInfo* display = findInventoryDisplay(
                        initialDisplays, info.outputSerial, info.outputName, &associationReason);
                    if (display == nullptr) {
                        setLayoutStatus(
                            QStringLiteral(
                                "Falha ao capturar janelas: janela '%1' sem monitor identificável: "
                                "%2; nada foi persistido.")
                                .arg(info.title.isEmpty() ? info.id : info.title,
                                     associationReason));
                        return;
                    }

                    WindowRule rule;
                    rule.selector.desktopFileName = info.desktopFileName;
                    rule.selector.resourceClass = info.resourceClass;
                    rule.selector.resourceName = info.resourceName;
                    rule.selector.windowRole = info.windowRole;
                    rule.selector.normalizedTitle = normalizeTitle(info.title);
                    rule.selector.titleKey = titleKeyFor(rule.selector.normalizedTitle);
                    rule.selector.outputName = display->name;
                    rule.selector.outputSerial = display->serialNumber;
                    rule.selector.normalWindow = info.normalWindow;
                    rule.selector.transient = info.transient;
                    rule.selector.ordinal = nextOrdinal.value(info.desktopFileName, 0);
                    nextOrdinal.insert(info.desktopFileName, rule.selector.ordinal + 1);
                    rule.x = info.geometry.x();
                    rule.y = info.geometry.y();
                    rule.width = info.geometry.width();
                    rule.height = info.geometry.height();
                    rule.desktop = info.desktop;
                    rule.screen = info.screen;
                    const bool hasStableIdentity = !rule.selector.desktopFileName.isEmpty() ||
                                                   !rule.selector.resourceClass.isEmpty() ||
                                                   !rule.selector.resourceName.isEmpty() ||
                                                   !rule.selector.windowRole.isEmpty() ||
                                                   !rule.selector.normalizedTitle.isEmpty() ||
                                                   !rule.selector.titleKey.isEmpty();
                    const bool volatileId =
                        info.id.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive);
                    if (!hasStableIdentity && !volatileId) {
                        rule.windowId = info.id;
                        rule.selector.legacyWindowId = info.id;
                    }
                    layout.windows.append(rule);
                }

                if (layout.windows.isEmpty()) {
                    setLayoutStatus(QStringLiteral("Falha ao capturar janelas [backend: %1]: "
                                                   "nenhuma janela normal observada; nada foi "
                                                   "persistido.")
                                        .arg(status));
                    return;
                }

                LayoutProfile profile;
                profile.workspaceId = workspaceId;
                profile.name = QStringLiteral("Disposição capturada");
                for (const DisplayInfo& display : initialDisplays) {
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

                QString error;
                const QList<LayoutProfile> existingProfiles =
                    m_repository->profiles(workspaceId, &error);
                if (!error.isEmpty()) {
                    setLayoutStatus(QStringLiteral("Falha ao capturar janelas: %1").arg(error));
                    return;
                }
                const QString captureKey = topologyKeyForDisplays(initialDisplays);
                QList<LayoutProfile> matching;
                for (const LayoutProfile& existing : existingProfiles) {
                    if (topologyKeyForSnapshots(existing.displays) == captureKey) {
                        matching.append(existing);
                    }
                }
                if (matching.size() > 1) {
                    setLayoutStatus(QStringLiteral("Falha ao capturar janelas: topologia ambígua "
                                                   "entre perfis existentes; nada "
                                                   "foi persistido."));
                    return;
                }
                const bool replacingRules =
                    !matching.isEmpty() && !matching.first().rules.isEmpty();
                if (matching.isEmpty()) {
                    profile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                    profile.isDefault =
                        std::none_of(existingProfiles.cbegin(), existingProfiles.cend(),
                                     [](const LayoutProfile& item) { return item.isDefault; });
                } else {
                    profile.id = matching.first().id;
                    profile.name = matching.first().name;
                    profile.isDefault = matching.first().isDefault;
                }

                QString saveError;
                if (!m_repository->saveCapturedLayoutAndProfile(workspaceId, layout, profile,
                                                                &saveError)) {
                    setLayoutStatus(
                        QStringLiteral("Falha ao guardar a disposição [backend: %1]: %2")
                            .arg(status, saveError.isEmpty() ? QStringLiteral("erro desconhecido")
                                                             : saveError));
                    return;
                }

                QString statusMessage =
                    QStringLiteral("Disposição guardada: %1 janela(s), %2 monitor(es) "
                                   "[backend: %3]")
                        .arg(layout.windows.size())
                        .arg(profile.displays.size())
                        .arg(status);
                if (replacingRules) {
                    statusMessage +=
                        QStringLiteral(
                            " Perfil '%1': regras existentes substituídas pela recaptura.")
                            .arg(profile.name);
                } else if (!matching.isEmpty()) {
                    statusMessage += QStringLiteral(" Perfil '%1' actualizado.").arg(profile.name);
                } else {
                    statusMessage += QStringLiteral(" Perfil guardado: %1.").arg(profile.name);
                }
                setLayoutStatus(statusMessage);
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
        setError(QStringLiteral("serviço de dados indisponível"));
        return;
    }

    QString error;
    const QList<LayoutProfile> profiles = m_repository->profiles(workspaceId, &error);
    if (!error.isEmpty()) {
        setError(QStringLiteral("Falha ao carregar perfis: %1").arg(error));
        return;
    }

    if (m_backend == nullptr) {
        QVariantMap result;
        for (const LayoutProfile& profile : profiles) {
            result.insert(
                profile.id,
                QVariantMap{{QStringLiteral("compatible"), false},
                            {QStringLiteral("reasons"),
                             QStringList{QStringLiteral("backend de janelas indisponível")}},
                            {QStringLiteral("issues"), QVariantList{}}});
        }
        m_profileCompatibilityError.clear();
        m_profileCompatibilities = result;
        Q_EMIT profileCompatibilitiesChanged();
        return;
    }

    QPointer<ActivationService> guard(this);
    m_backend->listDisplays([guard, this, workspaceId, requestId,
                             profiles](BackendResult backendResult) {
        if (!guard || requestId != m_profileCompatibilityRequest ||
            workspaceId != m_profileCompatibilityWorkspaceId) {
            return;
        }
        if (backendResult.status != CapabilityStatus::Supported) {
            const QString detail = backendResult.message.isEmpty()
                                       ? QStringLiteral("inventário de ecrãs indisponível")
                                       : backendResult.message;
            QVariantMap result;
            for (const LayoutProfile& profile : profiles) {
                result.insert(profile.id,
                              QVariantMap{{QStringLiteral("compatible"), false},
                                          {QStringLiteral("reasons"), QStringList{detail}},
                                          {QStringLiteral("issues"), QVariantList{}}});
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
            result.insert(profile.id,
                          QVariantMap{{QStringLiteral("compatible"), compatibility.compatible},
                                      {QStringLiteral("reasons"), reasons},
                                      {QStringLiteral("issues"), issues}});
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
        m_restoreTracker->cancel(); // Emite 'finished' com o motivo "cancelado".
    }
    m_restoreTracker->disconnect(this);
    if (!reportCancellation) {
        // start() cancelaria o ciclo anterior depois de ligar o novo 'finished':
        // cancela agora, sem manipulador, para não falsificar um "restauro cancelado".
        m_restoreTracker->cancel();
    }
    setLayoutProgress({});
}

void ActivationService::applyRestoredLayout(const WindowLayout& layout,
                                            const std::function<void(const QString&)>& report) {
    QPointer<ActivationService> guard(this);
    m_backend->restoreLayout(layout, [guard, this, report, layout](const BackendResult& result) {
        if (guard) {
            reportRestoreBackend(layout, report, result);
        }
    });
}

void ActivationService::applyLayoutRestore(const WindowLayout& layout,
                                           const QList<UserMatchRule>& userRules,
                                           const std::function<void(const QString&)>& report) {
    // Layouts antigos só conhecem o windowId: mantém-se o comportamento directo.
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
        applyRestoredLayout(layout, report);
        return;
    }

    const auto onFinished = [this, report, layout](bool success, const QString& message,
                                                   const QList<WindowMatch>& matches) {
        m_restorePending = false;
        setLayoutProgress({});
        if (!success) {
            report(QStringLiteral("Falha ao repor janelas: %1")
                       .arg(message == QStringLiteral("cancelado")
                                ? QStringLiteral("restauro cancelado")
                                : unresolvedDetail(message, matches, layout)));
            return;
        }
        WindowLayout resolved = layout;
        for (const WindowMatch& match : matches) {
            if (!strongEnough(match.confidence) || match.matchedWindowId.isEmpty() ||
                match.ruleIndex < 0 || match.ruleIndex >= resolved.windows.size()) {
                report(QStringLiteral("Falha ao repor janelas: correspondência incompleta."));
                return;
            }
            WindowRule resolvedRule = resolved.windows.at(match.ruleIndex);
            resolvedRule.windowId = match.matchedWindowId;
            resolved.windows.replace(match.ruleIndex, resolvedRule);
        }
        applyRestoredLayout(resolved, report);
    };

    QObject::connect(
        m_restoreTracker, &WindowStartupTracker::progress, this, [this](int matched, int total) {
            setLayoutProgress(QStringLiteral("Janelas: %1/%2").arg(matched).arg(total));
        });
    QObject::connect(m_restoreTracker, &WindowStartupTracker::finished, this, onFinished);
    m_restorePending = true;
    m_restoreTracker->start(selectors, m_restoreTimeoutMs, userRules);
}

void ActivationService::restoreLayoutForWorkspace(const QString& workspaceId, bool appendResult) {
    const auto report = [this, appendResult](const QString& message) {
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
        report(QStringLiteral("Falha ao repor janelas: %1").arg(unavailable));
        return;
    }
    if (m_repository == nullptr) {
        report(QStringLiteral("Falha ao repor janelas: serviço de dados indisponível."));
        return;
    }

    QString error;
    const std::optional<WindowLayout> layout = m_repository->windowLayout(workspaceId, &error);
    if (!error.isEmpty()) {
        report(QStringLiteral("Falha ao repor janelas: %1").arg(error));
        return;
    }
    if (!layout.has_value()) {
        report(QStringLiteral("Falha ao repor janelas: não existe disposição guardada."));
        return;
    }
    if (layout->windows.isEmpty()) {
        report(QStringLiteral("Falha ao repor janelas: não existem janelas guardadas."));
        return;
    }

    applyLayoutRestore(*layout, {}, report);
}

void ActivationService::restoreProfileWorkspace(const QString& workspaceId,
                                                const QString& profileId, bool appendResult) {
    const auto report = [this, appendResult](const QString& message) {
        setLayoutStatus(message);
        if (appendResult) {
            m_resultList.append(message);
            Q_EMIT resultListChanged();
        }
    };

    stopRestoreTracking(false);
    setLayoutStatus({});

    const QString unavailable = layoutBackendError(Capability::IdentifyDisplays);
    if (!unavailable.isEmpty()) {
        report(QStringLiteral("Falha ao repor janelas: %1").arg(unavailable));
        return;
    }
    const QString moveUnavailable = layoutBackendError(Capability::MoveResizeWindows);
    if (!moveUnavailable.isEmpty()) {
        report(QStringLiteral("Falha ao repor janelas: %1").arg(moveUnavailable));
        return;
    }
    if (m_repository == nullptr) {
        report(QStringLiteral("Falha ao repor janelas: serviço de dados indisponível."));
        return;
    }

    QString error;
    const QList<LayoutProfile> profiles = m_repository->profiles(workspaceId, &error);
    if (!error.isEmpty()) {
        report(QStringLiteral("Falha ao repor janelas: %1").arg(error));
        return;
    }
    if (profiles.isEmpty()) {
        // Sem perfis, layouts antigos continuam a restaurar pelo caminho legado.
        restoreLayoutForWorkspace(workspaceId, appendResult);
        return;
    }
    const auto found = std::find_if(
        profiles.cbegin(), profiles.cend(),
        [&profileId](const LayoutProfile& profile) { return profile.id == profileId; });
    if (!profileId.isEmpty() && found == profiles.cend()) {
        report(QStringLiteral("Falha ao repor janelas: perfil '%1' não existe.").arg(profileId));
        return;
    }

    const LayoutProfile manualProfile = profileId.isEmpty() ? LayoutProfile{} : *found;
    QPointer<ActivationService> guard(this);
    m_backend->listDisplays([guard, this, workspaceId, profileId, profiles, manualProfile,
                             report](BackendResult result) {
        if (!guard) {
            return;
        }
        if (result.status != CapabilityStatus::Supported || result.displays.isEmpty()) {
            const QString detail =
                result.message.isEmpty() ? QString() : QStringLiteral(": %1").arg(result.message);
            report(QStringLiteral("Falha ao repor janelas: inventário de ecrãs indisponível%1.")
                       .arg(detail));
            return;
        }
        // O compositor reporta um único desktopCount global, não uma cópia por perfil.
        const int desktopCount = result.displays.constFirst().desktopCount;
        QString reason;
        LayoutProfile selected;
        if (profileId.isEmpty()) {
            const std::optional<LayoutProfile> chosen =
                selectCompatibleProfile(profiles, result.displays, desktopCount, &reason);
            if (!chosen.has_value()) {
                report(QStringLiteral("Falha ao repor janelas: %1").arg(reason));
                return;
            }
            selected = *chosen;
        } else {
            selected = manualProfile;
        }
        const LayoutCompatibilityResult compatibility =
            LayoutCompatibility::check(selected, result.displays, desktopCount);
        if (!compatibility.compatible) {
            report(QStringLiteral("Falha ao repor janelas: perfil '%1' incompatível: %2")
                       .arg(selected.name, issueDetails(compatibility.issues)));
            return;
        }
        const RemapResult remap = remapProfileRules(selected, result.displays);
        if (!remap.ok) {
            report(QStringLiteral("Falha ao repor janelas: perfil '%1' incompatível: %2")
                       .arg(selected.name, remap.reason));
            return;
        }
        QString userRuleError;
        const QList<UserMatchRule> userRules = m_repository->userRules(workspaceId, &userRuleError);
        if (!userRuleError.isEmpty()) {
            report(QStringLiteral("Falha ao repor janelas: %1").arg(userRuleError));
            return;
        }
        WindowLayout layout;
        layout.id = selected.id;
        layout.workspaceId = selected.workspaceId;
        layout.name = selected.name;
        layout.windows = remap.rules;
        applyLayoutRestore(layout, userRules, report);
    });
}

void ActivationService::refreshBackendStatus() {
    // A1: apenas capacidades anunciáveis/validadas pela policy podem ser expostas.
    const QSet<Capability> announced = CompositorBackends::capabilities(m_compositor);
    m_backendId = announced.isEmpty() ? compositorName(m_compositor)
                                      : (m_backend == nullptr ? QStringLiteral("indisponível")
                                                              : m_backend->backendId());
    setBackendState(QStringLiteral("checking"), {}, {});
    if (announced.isEmpty()) {
        // Sem backend validado não se inicia qualquer acção de janela.
        setBackendState(
            QStringLiteral("unsupported"),
            QStringLiteral(
                "Compositor %1 detectado; sem backend validado — capacidades por validar.")
                .arg(compositorName(m_compositor)),
            {});
        return;
    }
    if (m_backend == nullptr) {
        setBackendState(QStringLiteral("unavailable"),
                        QStringLiteral("Sem backend de janelas disponível."), {});
        return;
    }
    QPointer<ActivationService> guard(this);
    m_backend->initialize([guard, this, announced](CapabilityStatus status) {
        if (!guard) {
            return;
        }
        QVariantList entries;
        // Intersecção explícita: backend->capabilities() nunca promove sozinho.
        const QSet<Capability> supported = status == CapabilityStatus::Supported
                                               ? m_backend->capabilities() & announced
                                               : QSet<Capability>{};
        for (Capability capability : kKnownCapabilities) {
            entries.append(
                QVariantMap{{QStringLiteral("name"), capabilityName(capability)},
                            {QStringLiteral("supported"), supported.contains(capability)}});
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
        m_launcher->cancel(); // O backend pode responder de forma síncrona.
    }
    setActive(false);
    m_entries.clear();
    m_currentWorkspaceId.clear();
    m_callback = {};
}

LaunchResult ActivationService::openTarget(const LaunchEntry& entry) const {
    const Kind kind = kindOf(entry);
    if (kind == Kind::File) {
        if (!validLocalPath(entry.path)) {
            return {LaunchStatus::Failed,
                    QStringLiteral("O ficheiro ou pasta indicado não existe: %1").arg(entry.path)};
        }
        const QUrl url = QUrl::fromLocalFile(QFileInfo(entry.path).absoluteFilePath());
        return QDesktopServices::openUrl(url)
                   ? LaunchResult{LaunchStatus::Launched, QStringLiteral("Ficheiro aberto.")}
                   : LaunchResult{LaunchStatus::Failed,
                                  QStringLiteral("Não foi possível abrir o ficheiro.")};
    }
    if (kind == Kind::Url) {
        const QUrl url(entry.path, QUrl::TolerantMode);
        const QString scheme = url.scheme();
        if (!url.isValid() ||
            (scheme != QStringLiteral("http") && scheme != QStringLiteral("https") &&
             scheme != QStringLiteral("mailto") && scheme != QStringLiteral("file"))) {
            return {LaunchStatus::InvalidEntry, QStringLiteral("O URL indicado não é suportado.")};
        }
        if (scheme == u"file" && !validLocalPath(url.toLocalFile())) {
            return {LaunchStatus::Failed, QStringLiteral("O ficheiro indicado no URL não existe.")};
        }
        return QDesktopServices::openUrl(url)
                   ? LaunchResult{LaunchStatus::Launched, QStringLiteral("URL aberto.")}
                   : LaunchResult{LaunchStatus::Failed,
                                  QStringLiteral("Não foi possível abrir o URL.")};
    }
    return {LaunchStatus::InvalidEntry, QStringLiteral("Tipo de acção desconhecido.")};
}

void ActivationService::activateNext() {
    if (!m_active || m_cancelled || m_index >= m_entries.size()) {
        const QString workspaceId = m_currentWorkspaceId;
        m_currentWorkspaceId.clear();
        setActive(false);
        m_entries.clear();
        m_callback = {};
        if (!m_cancelled && !workspaceId.isEmpty()) {
            // A activação nunca escolhe perfis manualmente nem interrompe o fluxo com diálogo.
            restoreProfileWorkspace(workspaceId, {}, true);
        }
        return;
    }

    const LaunchEntry current = m_entries.at(m_index);
    const int index = m_index;
    switch (kindOf(current)) {
    case Kind::Application:
        if (m_launcher == nullptr) {
            handleResult(index, {LaunchStatus::MissingApplication,
                                 QStringLiteral("Sem backend de lançamento.")});
        } else {
            m_launcher->launch(current,
                               [this, index](LaunchResult result) { handleResult(index, result); });
        }
        break;
    case Kind::File:
    case Kind::Url:
        handleResult(index, openTarget(current));
        break;
    case Kind::Invalid:
        handleResult(index,
                     {LaunchStatus::InvalidEntry, QStringLiteral("Tipo de acção desconhecido.")});
        break;
    }
}

void ActivationService::handleResult(int index, LaunchResult result) {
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
