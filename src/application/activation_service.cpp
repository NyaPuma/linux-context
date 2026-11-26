#include "activation_service.h"

#include "infrastructure/compositor_backends.h"
#include "infrastructure/xdg_desktop_entry.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>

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

} // namespace

ActivationService::ActivationService(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                                     WindowManagerBackend* backend, QObject* parent)
    : QObject(parent), m_repository(repository), m_launcher(launcher), m_backend(backend) {}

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
        for (const WindowInfo& info : result.windows) {
            WindowRule rule;
            rule.windowId = info.id;
            rule.x = info.geometry.x();
            rule.y = info.geometry.y();
            rule.width = info.geometry.width();
            rule.height = info.geometry.height();
            rule.desktop = info.desktop;
            rule.screen = info.screen;
            layout.windows.append(rule);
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
    });
}

void ActivationService::restoreWorkspaceLayout(const QString& workspaceId) {
    restoreLayoutForWorkspace(workspaceId, false);
}

void ActivationService::restoreLayoutForWorkspace(const QString& workspaceId, bool appendResult) {
    const auto report = [this, appendResult](const QString& message) {
        setLayoutStatus(message);
        if (appendResult) {
            m_resultList.append(message);
            Q_EMIT resultListChanged();
        }
    };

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

    QPointer<ActivationService> guard(this);
    m_backend->restoreLayout(*layout, [guard, this, report, layout](BackendResult result) {
        if (!guard) {
            return;
        }
        const QString status = backendStatusName(result.status);
        if (result.status != CapabilityStatus::Supported) {
            report(QStringLiteral("Falha ao repor janelas [backend: %1]: %2")
                       .arg(status, result.message.isEmpty()
                                        ? QStringLiteral("sem detalhe do backend")
                                        : result.message));
            return;
        }
        report(QStringLiteral("Disposição reposta: %1 janela(s) [backend: %2]")
                   .arg(layout->windows.size())
                   .arg(status));
    });
}

void ActivationService::refreshBackendStatus() {
    const QSet<Capability> validated = CompositorBackends::capabilities(m_compositor);
    m_backendId = validated.isEmpty() ? compositorName(m_compositor)
                                      : (m_backend == nullptr ? QStringLiteral("indisponível")
                                                              : m_backend->backendId());
    setBackendState(QStringLiteral("checking"), {}, {});
    if (validated.isEmpty()) {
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
    m_backend->initialize([guard, this, validated](CapabilityStatus status) {
        if (!guard) {
            return;
        }
        QVariantList entries;
        const QSet<Capability> supported = status == CapabilityStatus::Supported
                                               ? m_backend->capabilities() & validated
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
            restoreLayoutForWorkspace(workspaceId, true);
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
