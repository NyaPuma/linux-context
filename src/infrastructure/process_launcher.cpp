#include "process_launcher.h"

#include "xdg_desktop_entry.h"

#include <QCoreApplication>
#include <QEvent>
#include <QProcess>
#include <memory>

namespace {
constexpr int startupTimeoutMs = 30'000;
}

ProcessLauncher::ProcessLauncher(QObject* parent) : QObject(parent) {
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        complete({LaunchStatus::TimedOut, QStringLiteral("Launch took more than 30 seconds.")});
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
        callback({LaunchStatus::Failed, QStringLiteral("A launch is already in progress.")});
        return;
    }

    const auto application = XdgDesktopEntry::find(entry.desktopId);
    if (!application.has_value()) {
        callback({LaunchStatus::MissingApplication,
                  QStringLiteral("Application not found: %1").arg(entry.desktopId)});
        return;
    }
    if (application->tryExecMissing) {
        callback({LaunchStatus::MissingApplication,
                  QStringLiteral("The application indicated by TryExec is not available.")});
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
    auto process = std::make_unique<QProcess>(this);
    m_process = process.get();
    if (!command->workingDirectory.isEmpty()) {
        process->setWorkingDirectory(command->workingDirectory);
    }

    connect(process.get(), &QProcess::started, this,
            [this] { complete({LaunchStatus::Launched, QStringLiteral("Application started.")}); });
    connect(process.get(), &QProcess::errorOccurred, this, [this, processPtr = process.get()] {
        complete({LaunchStatus::Failed, processPtr->errorString()});
    });
    connect(process.get(), qOverload<int, QProcess::ExitStatus>(&QProcess::finished), process.get(),
            &QObject::deleteLater);

    m_timeout.start(startupTimeoutMs);
    process->start(command->program, command->arguments);
    process.release();
}

void ProcessLauncher::cancel() {
    complete({LaunchStatus::Cancelled, QStringLiteral("Launch cancelled.")});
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
        m_process->disconnect(this);
        m_process->setParent(nullptr);
        m_process->deleteLater();
    }
    m_process = nullptr;
    callback(result);
}
