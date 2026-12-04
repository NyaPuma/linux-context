#pragma once

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

// Shared root used by engine, dispatcher, and serialization: canonicalizes symlinks also when the
// watched file does not exist yet (uses the parent folder, which is already resolved).
namespace AutomationPathGuard {

inline QString canonicalize(const QString& path) {
    const QFileInfo info(path);
    QString canonical = info.canonicalFilePath();
    if (canonical.isEmpty()) {
        const QString parent = QFileInfo(info.absolutePath()).canonicalFilePath();
        if (!parent.isEmpty()) {
            canonical = QDir(parent).filePath(info.fileName());
        }
    }
    return QDir::cleanPath(canonical.isEmpty() ? path : canonical);
}

inline QStringList allowedRoots() {
    QStringList roots{QDir::homePath()};
    for (const auto location :
         {QStandardPaths::AppDataLocation, QStandardPaths::AppLocalDataLocation}) {
        const QString root = QStandardPaths::writableLocation(location);
        if (!root.isEmpty()) {
            roots.append(root);
        }
    }
    return roots;
}

inline bool insideAllowedRoots(const QString& path) {
    if (!QDir::isAbsolutePath(path)) {
        return false;
    }
    const QString clean = canonicalize(path);
    for (const QString& root : allowedRoots()) {
        const QString cleanRoot = canonicalize(root);
        if (clean == cleanRoot || clean.startsWith(cleanRoot + QStringLiteral("/"))) {
            return true;
        }
    }
    return false;
}

} // namespace AutomationPathGuard
