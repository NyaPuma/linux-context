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
            *error = QStringLiteral("Caminho da pasta de dados inválido.");
        }
        return false;
    }
    if (QFileInfo(path).isSymLink()) {
        if (error != nullptr) {
            *error =
                QStringLiteral("A pasta de dados não pode ser uma ligação simbólica (symlink): %1")
                    .arg(path);
        }
        return false;
    }
    if (!QFileInfo(path).exists() && !QDir().mkpath(path)) {
        if (error != nullptr) {
            *error = QStringLiteral("Não foi possível criar a pasta de dados: %1").arg(path);
        }
        return false;
    }
    // Apenas esta pasta é apertada: os pais podem ser controlados pelo utilizador (XDG_DATA_HOME).
    if (!QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        if (error != nullptr) {
            *error = QStringLiteral("Não foi possível proteger a pasta de dados: %1").arg(path);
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
        qWarning().noquote() << QStringLiteral("Falha ao aplicar 0600: %1").arg(path);
    }
}

} // namespace FilePermissions
