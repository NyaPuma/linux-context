#pragma once

#include "domain/launch_entry.h"

#include <QString>
#include <functional>

enum class LaunchStatus { Launched, MissingApplication, InvalidEntry, Failed, Cancelled, TimedOut };

struct LaunchResult final {
    LaunchStatus status;
    QString message;
};

class ApplicationLauncher {
  public:
    virtual ~ApplicationLauncher() = default;

    virtual void launch(const LaunchEntry& entry, std::function<void(LaunchResult)> callback) = 0;
    virtual void cancel() = 0;
};
