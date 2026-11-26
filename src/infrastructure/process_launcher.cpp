#include "process_launcher.h"

#include "xdg_desktop_entry.h"

#include <QProcess>

namespace {
constexpr int startupTimeoutMs = 30'000;
}

ProcessLauncher::ProcessLauncher(QObject* parent) : QObject(parent) {
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        complete(
            {LaunchStatus::TimedOut, QStringLiteral("O lançamento demorou mais de 30 segundos.")});
    });
}

ProcessLauncher::~ProcessLauncher() {
    cancel();
}

void ProcessLauncher::launch(const LaunchEntry& entry, std::function<void(LaunchResult)> callback) {
    if (!callback) {
        return;
    }
    if (m_callback) {
        callback({LaunchStatus::Failed, QStringLiteral("Já existe um lançamento em curso.")});
        return;
    }

    const auto application = XdgDesktopEntry::find(entry.desktopId);
    if (!application.has_value()) {
        callback({LaunchStatus::MissingApplication,
                  QStringLiteral("Aplicação não encontrada: %1").arg(entry.desktopId)});
        return;
    }
    if (application->tryExecMissing) {
        callback({LaunchStatus::MissingApplication,
                  QStringLiteral("A aplicação indicada por TryExec não está disponível.")});
        return;
    }
    if (!application->error.isEmpty()) {
        callback({LaunchStatus::InvalidEntry, application->error});
        return;
    }

    QString error;
    const auto command = buildLaunchCommand(*application, entry, &error);
    if (!command.has_value()) {
        callback({LaunchStatus::InvalidEntry, error});
        return;
    }

    m_callback = std::move(callback);
    auto* process = new QProcess(this);
    m_process = process;
    if (!command->workingDirectory.isEmpty()) {
        process->setWorkingDirectory(command->workingDirectory);
    }

    connect(process, &QProcess::started, this,
            [this] { complete({LaunchStatus::Launched, QStringLiteral("Aplicação iniciada.")}); });
    connect(process, &QProcess::errorOccurred, this,
            [this, process] { complete({LaunchStatus::Failed, process->errorString()}); });
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), process,
            &QObject::deleteLater);

    m_timeout.start(startupTimeoutMs);
    process->start(command->program, command->arguments);
}

void ProcessLauncher::cancel() {
    complete({LaunchStatus::Cancelled, QStringLiteral("Lançamento cancelado.")});
}

void ProcessLauncher::complete(LaunchResult result) {
    if (!m_callback) {
        return;
    }
    const auto callback = std::move(m_callback);
    m_callback = {};
    m_timeout.stop();

    if (result.status != LaunchStatus::Launched && m_process != nullptr) {
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
        }
        m_process->deleteLater();
    }
    m_process = nullptr;
    callback(result);
}
