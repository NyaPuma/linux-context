#pragma once

#include <QDateTime>
#include <QString>

struct Workspace final {
    QString id;
    QString name;
    QString description;
    QDateTime createdAt;
};
