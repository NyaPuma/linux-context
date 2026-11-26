#pragma once

#include "domain/ports/application_launcher.h"

#include <QObject>
#include <QTimer>
#include <functional>

class QProcess;

class ProcessLauncher final : public QObject, public ApplicationLauncher {
  public:
    explicit ProcessLauncher(QObject* parent = nullptr);
    ~ProcessLauncher() override;

    void launch(const LaunchEntry& entry, std::function<void(LaunchResult)> callback) override;
    void cancel() override;

  private:
    void complete(LaunchResult result);

    QProcess* m_process = nullptr;
    QTimer m_timeout;
    std::function<void(LaunchResult)> m_callback;
};
