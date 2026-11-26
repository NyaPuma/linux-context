#include "activation_service.h"

#include "infrastructure/xdg_desktop_entry.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>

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

} // namespace

ActivationService::ActivationService(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                                     QObject* parent)
    : QObject(parent), m_repository(repository), m_launcher(launcher) {}

QStringList ActivationService::preview(const QString& workspaceId) const {
    QStringList lines;
    if (m_repository == nullptr) {
        return {QStringLiteral("Serviço de dados indisponível.")};
    }

    QString error;
    const QList<LaunchEntry> entries = m_repository->launchEntries(workspaceId, &error);
    if (!error.isEmpty()) {
        return {QStringLiteral("Erro: %1").arg(error)};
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
        return;
    }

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
    const QStringList lines = preview(workspaceId);
    if (m_previewList == lines) {
        return;
    }
    m_previewList = lines;
    Q_EMIT previewListChanged();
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
        setActive(false);
        m_entries.clear();
        m_callback = {};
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
