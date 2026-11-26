#pragma once

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QStringList>

enum class TriggerKind { Manual, SessionStart, FileAppeared, Timer };

inline constexpr int kMaxAutomationDelayMs = 5 * 60 * 1000;

struct AutomationAction final {
    QString id;
    QString type;
    QString target;
    int delayMs = 0;
};

struct AutomationRun final {
    QString id;
    QDateTime startedAt;
    QDateTime finishedAt;
    QString status;
    QStringList log;
};

Q_DECLARE_METATYPE(AutomationRun)
