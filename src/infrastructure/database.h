#pragma once

#include <QSqlDatabase>
#include <QString>

class Database final {
  public:
    explicit Database(const QString& databasePath);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    [[nodiscard]] bool open(QString* error = nullptr);
    [[nodiscard]] bool initialize(QString* error = nullptr);
    [[nodiscard]] bool applyMigrations(QString* error = nullptr);
    [[nodiscard]] QSqlDatabase database() const;
    [[nodiscard]] QString path() const;

  private:
    [[nodiscard]] bool runMigration(int version, QString* error);
    void restrictFilePermissions();

    QString m_path;
    QString m_connectionName;
    QSqlDatabase m_database;
    bool m_initialized = false;
};
