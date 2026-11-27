#pragma once

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>

namespace FilePermissions {

[[nodiscard]] inline QString configFilePath(const QString& name,
                                            QStandardPaths::StandardLocation location) {
    if (name.isEmpty()) {
        return {};
    }
    if (QFileInfo(name).isAbsolute()) {
        return name;
    }
    return QDir(QStandardPaths::writableLocation(location)).filePath(name);
}

inline void restrictToOwner(const QString& path) {
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return;
    }
    if (!QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner)) {
        qWarning().noquote() << QStringLiteral("Falha ao aplicar 0600: %1").arg(path);
    }
}

} // namespace FilePermissions
