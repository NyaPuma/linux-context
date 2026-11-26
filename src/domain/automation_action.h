#pragma once

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QStringList>

enum class TriggerKind { Manual, SessionStart, FileAppeared, Timer };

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
