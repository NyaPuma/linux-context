#include "activation_service.h"

#include "application/layout_compatibility.h"
#include "application/window_startup_tracker.h"
#include "domain/window_identity.h"
#include "infrastructure/compositor_backends.h"
#include "infrastructure/xdg_desktop_entry.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QHash>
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
        leaf = selector.legacyWindowId;
    }
    if (leaf.isEmpty()) {
        leaf = QString::number(index);
    }
    if (!selector.desktopFileName.isEmpty() && selector.desktopFileName != leaf) {
        return QStringLiteral("%1 (%2)").arg(selector.desktopFileName, leaf);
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
            unresolved.append(
                QStringLiteral("Aplicação em falta: %1")
                    .arg(selector.desktopFileName.isEmpty() ? label : selector.desktopFileName));
        } else if (match.reason == QStringLiteral("ambiguous")) {
            unresolved.append(QStringLiteral("Correspondência ambígua: %1").arg(label));
        } else {
            unresolved.append(QStringLiteral("Janela em falta: %1").arg(label));
        }
    }
    return unresolved.isEmpty() ? message
                                : QStringLiteral("%1 (%2)").arg(message, unresolved.join(u';'));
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
    const QString unavailable = layoutBackendError(Capability::EnumerateWindows);
    if (!unavailable.isEmpty()) {
        setLayoutStatus(QStringLiteral("Falha ao capturar janelas: %1").arg(unavailable));
        return;
    }
    if (m_repository == nullptr) {
        setLayoutStatus(
            QStringLiteral("Falha ao capturar janelas: serviço de dados indisponível."));
        return;
    }

    QPointer<ActivationService> guard(this);
    m_backend->captureLayout([guard, this, workspaceId](BackendResult result) {
        if (!guard) {
            return;
        }
        const QString status = backendStatusName(result.status);
        if (result.status != CapabilityStatus::Supported) {
            setLayoutStatus(QStringLiteral("Falha ao capturar janelas [backend: %1]: %2")
                                .arg(status, result.message.isEmpty()
                                                 ? QStringLiteral("sem detalhe do backend")
                                                 : result.message));
            return;
        }
        if (result.windows.isEmpty()) {
            setLayoutStatus(QStringLiteral("Falha ao capturar janelas [backend: %1]: "
                                           "nenhuma janela observada")
                                .arg(status));
            return;
        }

        WindowLayout layout;
        layout.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        layout.workspaceId = workspaceId;
        layout.name = QStringLiteral("Disposição capturada");
        QHash<QString, int> nextOrdinal;
        for (const WindowInfo& info : result.windows) {
            if (!info.normalWindow || info.transient || info.id.isEmpty()) {
                continue;
            }
            WindowRule rule;
            rule.selector.desktopFileName = info.desktopFileName;
            rule.selector.resourceClass = info.resourceClass;
            rule.selector.resourceName = info.resourceName;
            rule.selector.windowRole = info.windowRole;
            rule.selector.normalizedTitle = normalizeTitle(info.title);
            rule.selector.titleKey = titleKeyFor(rule.selector.normalizedTitle);
            rule.selector.outputName = info.outputName;
            rule.selector.outputSerial = info.outputSerial;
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
            // Identificadores de sessão (incluindo address Hyprland 0x...) nunca são persistidos
            // como identidade estável; a resolução faz-se pelo selector no restauro.
            const bool hasStableIdentity =
                !rule.selector.desktopFileName.isEmpty() ||
                !rule.selector.resourceClass.isEmpty() || !rule.selector.resourceName.isEmpty() ||
                !rule.selector.windowRole.isEmpty() || !rule.selector.normalizedTitle.isEmpty() ||
                !rule.selector.titleKey.isEmpty();
            const bool volatileId = info.id.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive);
            if (!hasStableIdentity && !volatileId) {
                rule.windowId = info.id;
                rule.selector.legacyWindowId = info.id;
            }
            layout.windows.append(rule);
        }
        if (layout.windows.isEmpty()) {
            setLayoutStatus(QStringLiteral("Falha ao capturar janelas [backend: %1]: "
                                           "nenhuma janela normal observada")
                                .arg(status));
            return;
        }

        QString error;
        if (!m_repository->saveWindowLayout(workspaceId, layout, &error)) {
            setLayoutStatus(
                QStringLiteral("Falha ao guardar a disposição [backend: %1]: %2")
                    .arg(status, error.isEmpty() ? QStringLiteral("erro desconhecido") : error));
            return;
        }
        setLayoutStatus(QStringLiteral("Disposição guardada: %1 janela(s) [backend: %2]")
                            .arg(layout.windows.size())
                            .arg(status));

        QString outputSerial;
        QString outputName;
        for (const WindowRule& rule : layout.windows) {
            if (outputSerial.isEmpty() && !rule.selector.outputSerial.isEmpty()) {
                outputSerial = rule.selector.outputSerial;
            }
            if (outputName.isEmpty() && !rule.selector.outputName.isEmpty()) {
                outputName = rule.selector.outputName;
            }
        }
        captureProfileForWorkspace(workspaceId, layout.windows, outputSerial, outputName);
    });
}

void ActivationService::captureProfileForWorkspace(const QString& workspaceId,
                                                   const QList<WindowRule>& rules,
                                                   const QString& outputSerial,
                                                   const QString& outputName) {
    if (m_backend == nullptr || (outputSerial.isEmpty() && outputName.isEmpty())) {
        return;
    }
    QPointer<ActivationService> guard(this);
    m_backend->listDisplays([guard, this, workspaceId, rules, outputSerial,
                             outputName](BackendResult result) {
        if (!guard) {
            return;
        }
        if (result.status != CapabilityStatus::Supported || result.displays.isEmpty()) {
            appendLayoutStatus(
                QStringLiteral("Perfil não criado: inventário de ecrãs indisponível."));
            return;
        }
        const DisplayInfo* target = nullptr;
        for (const DisplayInfo& display : result.displays) {
            if (!outputSerial.isEmpty() && display.serialNumber == outputSerial) {
                target = &display;
                break;
            }
            if (outputSerial.isEmpty() && display.name == outputName) {
                target = &display;
                break;
            }
        }
        if (target == nullptr || m_repository == nullptr) {
            appendLayoutStatus(QStringLiteral("Perfil não criado: saída corrente ausente."));
            return;
        }

        QString error;
        QList<LayoutProfile> profiles = m_repository->profiles(workspaceId, &error);
        if (!error.isEmpty()) {
            appendLayoutStatus(QStringLiteral("Perfil não guardado: %1").arg(error));
            return;
        }
        LayoutProfile profile;
        for (LayoutProfile& existing : profiles) {
            const bool sameOutput = outputSerial.isEmpty() ? existing.outputKey == outputName
                                                           : existing.outputSerial == outputSerial;
            if (sameOutput) {
                profile = existing;
                break;
            }
        }
        const bool replacingRules = !profile.id.isEmpty() && !profile.rules.isEmpty();
        if (profile.id.isEmpty()) {
            profile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            profile.name = target->name;
            profile.isDefault =
                std::none_of(profiles.cbegin(), profiles.cend(),
                             [](const LayoutProfile& item) { return item.isDefault; });
        }
        profile.workspaceId = workspaceId;
        profile.outputKey = target->name;
        profile.outputSerial = target->serialNumber;
        profile.width = target->width;
        profile.height = target->height;
        profile.scalePercent = static_cast<int>(std::lround(target->scale * 100.0));
        if (replacingRules) {
            appendLayoutStatus(
                QStringLiteral("Perfil '%1': regras existentes substituídas pela recaptura.")
                    .arg(profile.name));
        }
        profile.rules = rules;
        if (!m_repository->saveProfile(profile, &error)) {
            appendLayoutStatus(
                QStringLiteral("Perfil não guardado: %1")
                    .arg(error.isEmpty() ? QStringLiteral("erro desconhecido") : error));
            return;
        }
        appendLayoutStatus(QStringLiteral("Perfil guardado: %1.").arg(profile.name));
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
        layout.windows = selected.rules;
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
