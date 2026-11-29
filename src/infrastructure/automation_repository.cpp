#include "automation_repository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace {

void setError(QString* target, const QString& message) {
    if (target != nullptr) {
        *target = message;
    }
}

QString logToJson(const QStringList& log) {
    return QString::fromUtf8(
        QJsonDocument(QJsonArray::fromStringList(log)).toJson(QJsonDocument::Compact));
}

QStringList logFromJson(const QString& json) {
    QStringList result;
    const QJsonArray array = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const QJsonValue& value : array) {
        if (value.isString()) {
            result.append(value.toString());
        }
    }
    return result;
}

} // namespace

AutomationRepository::AutomationRepository(Database* database) : m_database(database) {}

bool AutomationRepository::initialize(QString* error) {
    if (m_initialized) {
        return true;
    }
    if (m_database == nullptr || !m_database->initialize(error)) {
        if (m_database == nullptr) {
            setError(error, QStringLiteral("Serviço de dados indisponível."));
        }
        return false;
    }
    m_initialized = true;
    return true;
}

bool AutomationRepository::saveRun(const AutomationRun& run, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("Histórico ainda não inicializado."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO automation_history (id, started_at, finished_at, status, log, "
        "source_workspace_id, source_automation_id) "
        "VALUES (:id, :started_at, :finished_at, :status, :log, :source_workspace_id, "
        ":source_automation_id)"));
    query.bindValue(QStringLiteral(":id"), run.id);
    query.bindValue(QStringLiteral(":started_at"), run.startedAt.toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":finished_at"), run.finishedAt.toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":status"), run.status);
    query.bindValue(QStringLiteral(":log"), logToJson(run.log));
    query.bindValue(QStringLiteral(":source_workspace_id"), run.sourceWorkspaceId);
    query.bindValue(QStringLiteral(":source_automation_id"), run.sourceAutomationId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }

    query.prepare(QStringLiteral(
        "DELETE FROM automation_history WHERE rowid NOT IN "
        "(SELECT rowid FROM automation_history ORDER BY rowid DESC LIMIT :max_runs)"));
    query.bindValue(QStringLiteral(":max_runs"), kMaxRuns);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    if (!database.commit()) {
        setError(error, database.lastError().text());
        return false;
    }
    return true;
}

QList<AutomationRun> AutomationRepository::history(QString* error) const {
    QList<AutomationRun> runs;
    if (!m_initialized) {
        setError(error, QStringLiteral("Histórico ainda não inicializado."));
        return runs;
    }

    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("SELECT id, started_at, finished_at, status, log, "
                                 "source_workspace_id, source_automation_id "
                                 "FROM automation_history ORDER BY rowid DESC"));
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return runs;
    }
    while (query.next()) {
        AutomationRun run;
        run.id = query.value(0).toString();
        run.startedAt = QDateTime::fromString(query.value(1).toString(), Qt::ISODateWithMs);
        run.finishedAt = QDateTime::fromString(query.value(2).toString(), Qt::ISODateWithMs);
        run.status = query.value(3).toString();
        run.log = logFromJson(query.value(4).toString());
        run.sourceWorkspaceId = query.value(5).toString();
        run.sourceAutomationId = query.value(6).toString();
        runs.append(run);
    }
    return runs;
}
