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

[[nodiscard]] inline bool ensurePrivateDirectory(const QString& path, QString* error = nullptr) {
    if (path.isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("Invalid data folder path.");
        }
        return false;
    }
    if (QFileInfo(path).isSymLink()) {
        if (error != nullptr) {
            *error =
                QStringLiteral("The data folder cannot be a symbolic link (symlink): %1")
                    .arg(path);
        }
        return false;
    }
    if (!QFileInfo(path).exists() && !QDir().mkpath(path)) {
        if (error != nullptr) {
            *error = QStringLiteral("Could not create data folder: %1").arg(path);
        }
        return false;
    }
    // Only this folder is tightened: parents may be controlled by the user (XDG_DATA_HOME).
    if (!QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        if (error != nullptr) {
            *error = QStringLiteral("Could not protect data folder: %1").arg(path);
        }
        return false;
    }
    return true;
}

inline void restrictToOwner(const QString& path) {
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return;
    }
    if (!QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner)) {
        qWarning().noquote() << QStringLiteral("Failed to apply 0600: %1").arg(path);
    }
}

} // namespace FilePermissions
