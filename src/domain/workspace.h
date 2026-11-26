#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>

struct Workspace final {
    QString id;
    QString name;
    QString description;
    QDateTime createdAt;
    QString iconName;
    QString accentColor;
    QStringList tags;
    bool favorite = false;
    bool archived = false;
    int sortOrder = 0;
    QDateTime updatedAt;
};
