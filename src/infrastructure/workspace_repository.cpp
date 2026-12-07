#include "workspace_repository.h"

#include "domain/window_selector_json.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <optional>

namespace {

constexpr auto workspaceColumns =
    "id, name, description, created_at, icon_name, accent_color, tags, "
    "favorite, archived, sort_order, updated_at";

constexpr auto automationColumns =
    "id, workspace_id, name, trigger, enabled, actions, trigger_path, trigger_interval_ms, "
    "consent_given, consent_revision, consent_revision_at_grant, granted_permissions, "
    "permissions_version";

QString selectStatement(bool includeArchived) {
    return QStringLiteral("SELECT %1 FROM workspaces%2 ORDER BY sort_order, created_at")
        .arg(QString::fromLatin1(workspaceColumns),
             includeArchived ? QString() : QStringLiteral(" WHERE archived = 0"));
}

QString nonNull(const QString& value) {
    return value.isNull() ? QStringLiteral("") : value;
}

QString tagsToJson(const QStringList& tags) {
    QJsonArray array = QJsonArray::fromStringList(tags);
    QJsonDocument document(array);
    return QString::fromUtf8(document.toJson(QJsonDocument::JsonFormat::Compact));
}

QStringList tagsFromJson(const QString& json) {
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    const QJsonArray array = document.array();
    QStringList tags;
    for (qsizetype index = 0; index < array.size(); ++index) {
        tags.append(array.at(index).toString());
    }
    return tags;
}

QString objectArrayToJson(const QJsonArray& array) {
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::JsonFormat::Compact));
}

QString displaysToJson(const QList<DisplaySnapshot>& displays) {
    QJsonArray array;
    for (const DisplaySnapshot& display : displays) {
        QJsonObject object;
        object.insert(QStringLiteral("name"), display.name);
        object.insert(QStringLiteral("serialNumber"), display.serialNumber);
        object.insert(QStringLiteral("width"), display.width);
        object.insert(QStringLiteral("height"), display.height);
        object.insert(QStringLiteral("scalePercent"), display.scalePercent);
        object.insert(QStringLiteral("logicalOriginX"), display.logicalOriginX);
        object.insert(QStringLiteral("logicalOriginY"), display.logicalOriginY);
        object.insert(QStringLiteral("hasLogicalOrigin"), display.hasLogicalOrigin);
        array.append(object);
    }
    return objectArrayToJson(array);
}

std::optional<QList<DisplaySnapshot>> displaysFromJson(const QString& json) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        return std::nullopt;
    }

    const auto readInt = [](const QJsonObject& object, const QString& key, int* out) -> bool {
        const QJsonValue value = object.value(key);
        if (!value.isDouble()) {
            return false;
        }
        const double number = value.toDouble();
        const qint64 integer = static_cast<qint64>(number);
        if (static_cast<double>(integer) != number) {
            return false;
        }
        if (integer < std::numeric_limits<int>::min() ||
            integer > std::numeric_limits<int>::max()) {
            return false;
        }
        *out = static_cast<int>(integer);
        return true;
    };

    QList<DisplaySnapshot> displays;
    for (const QJsonValue& value : document.array()) {
        if (!value.isObject()) {
            return std::nullopt;
        }
        const QJsonObject object = value.toObject();
        static const QStringList requiredKeys = {
            QStringLiteral("name"),           QStringLiteral("serialNumber"),
            QStringLiteral("width"),          QStringLiteral("height"),
            QStringLiteral("scalePercent"),   QStringLiteral("logicalOriginX"),
            QStringLiteral("logicalOriginY"), QStringLiteral("hasLogicalOrigin"),
        };
        if (object.size() != requiredKeys.size()) {
            return std::nullopt;
        }
        for (const QString& key : requiredKeys) {
            if (!object.contains(key)) {
                return std::nullopt;
            }
        }
        const QJsonValue nameValue = object.value(QStringLiteral("name"));
        const QJsonValue serialValue = object.value(QStringLiteral("serialNumber"));
        const QJsonValue hasOriginValue = object.value(QStringLiteral("hasLogicalOrigin"));
        if (!nameValue.isString() || !serialValue.isString() || !hasOriginValue.isBool()) {
            return std::nullopt;
        }

        DisplaySnapshot display;
        display.name = nameValue.toString();
        display.serialNumber = serialValue.toString();
        if (!readInt(object, QStringLiteral("width"), &display.width) ||
            !readInt(object, QStringLiteral("height"), &display.height) ||
            !readInt(object, QStringLiteral("scalePercent"), &display.scalePercent) ||
            !readInt(object, QStringLiteral("logicalOriginX"), &display.logicalOriginX) ||
            !readInt(object, QStringLiteral("logicalOriginY"), &display.logicalOriginY)) {
            return std::nullopt;
        }
        display.hasLogicalOrigin = hasOriginValue.toBool();
        displays.append(display);
    }
    return displays;
}

QString windowsToJson(const QList<WindowRule>& windows) {
    QJsonArray array;
    for (const WindowRule& rule : windows) {
        QJsonObject object;
        object.insert(QStringLiteral("windowId"), rule.windowId);
        object.insert(QStringLiteral("selector"), WindowSelectorJson::toJson(rule.selector));
        object.insert(QStringLiteral("x"), rule.x);
        object.insert(QStringLiteral("y"), rule.y);
        object.insert(QStringLiteral("width"), rule.width);
        object.insert(QStringLiteral("height"), rule.height);
        object.insert(QStringLiteral("desktop"), rule.desktop);
        object.insert(QStringLiteral("screen"), rule.screen);
        array.append(object);
    }
    return objectArrayToJson(array);
}

QString actionsToJson(const QList<AutomationAction>& actions) {
    QJsonArray array;
    for (const AutomationAction& action : actions) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), action.id);
        object.insert(QStringLiteral("type"), action.type);
        object.insert(QStringLiteral("target"), action.target);
        object.insert(QStringLiteral("delayMs"), action.delayMs);
        object.insert(QStringLiteral("conditions"), QJsonArray::fromStringList(action.conditions));
        object.insert(QStringLiteral("requiredPermissions"),
                      QJsonArray::fromStringList(action.requiredPermissions));
        object.insert(QStringLiteral("confirmBeforeRun"), action.confirmBeforeRun);
        array.append(object);
    }
    return objectArrayToJson(array);
}

QJsonArray storedArray(const QString& json) {
    return QJsonDocument::fromJson(json.toUtf8()).array();
}

QList<WindowRule> windowsFromJson(const QString& json) {
    QList<WindowRule> windows;
    for (const auto& value : storedArray(json)) {
        const QJsonObject object = value.toObject();
        WindowRule rule;
        rule.windowId = object.value(QStringLiteral("windowId")).toString();
        const QJsonValue selector = object.value(QStringLiteral("selector"));
        rule.selector = selector.isObject() ? WindowSelectorJson::fromJson(selector.toObject())
                                            : WindowSelector();
        if (rule.selector.legacyWindowId.isEmpty()) {
            rule.selector.legacyWindowId = rule.windowId;
        }
        rule.x = static_cast<int>(object.value(QStringLiteral("x")).toInteger());
        rule.y = static_cast<int>(object.value(QStringLiteral("y")).toInteger());
        rule.width = static_cast<int>(object.value(QStringLiteral("width")).toInteger());
        rule.height = static_cast<int>(object.value(QStringLiteral("height")).toInteger());
        rule.desktop = static_cast<int>(object.value(QStringLiteral("desktop")).toInteger(-1));
        rule.screen = static_cast<int>(object.value(QStringLiteral("screen")).toInteger(-1));
        windows.append(rule);
    }
    return windows;
}

QList<AutomationAction> actionsFromJson(const QString& json) {
    QList<AutomationAction> actions;
    for (const auto& value : storedArray(json)) {
        const QJsonObject object = value.toObject();
        AutomationAction action;
        action.id = object.value(QStringLiteral("id")).toString();
        action.type = object.value(QStringLiteral("type")).toString();
        action.target = object.value(QStringLiteral("target")).toString();
        action.delayMs = static_cast<int>(object.value(QStringLiteral("delayMs")).toInteger());
        action.conditions =
            tagsFromJson(objectArrayToJson(object.value(QStringLiteral("conditions")).toArray()));
        action.requiredPermissions = tagsFromJson(
            objectArrayToJson(object.value(QStringLiteral("requiredPermissions")).toArray()));
        action.confirmBeforeRun = object.value(QStringLiteral("confirmBeforeRun")).toBool();
        actions.append(action);
    }
    return actions;
}

Workspace workspaceFromQuery(const QSqlQuery& query) {
    Workspace workspace;
    workspace.id = query.value(0).toString();
    workspace.name = query.value(1).toString();
    workspace.description = query.value(2).toString();
    workspace.createdAt = QDateTime::fromString(query.value(3).toString(), Qt::ISODateWithMs);
    workspace.iconName = query.value(4).toString();
    workspace.accentColor = query.value(5).toString();
    workspace.tags = tagsFromJson(query.value(6).toString());
    workspace.favorite = query.value(7).toInt() != 0;
    workspace.archived = query.value(8).toInt() != 0;
    workspace.sortOrder = query.value(9).toInt();
    workspace.updatedAt = QDateTime::fromString(query.value(10).toString(), Qt::ISODateWithMs);
    return workspace;
}

} // namespace

WorkspaceRepository::WorkspaceRepository(const QString& databasePath)
    : m_database(new Database(databasePath)), m_ownedDatabase(true) {}

WorkspaceRepository::WorkspaceRepository(Database* database) : m_database(database) {}

WorkspaceRepository::~WorkspaceRepository() {
    if (m_ownedDatabase) {
        delete m_database;
    }
}

bool WorkspaceRepository::initialize(QString* error) {
    if (m_initialized) {
        return true;
    }

    const bool success = m_database->initialize(error);
    if (success) {
        m_initialized = true;
    }
    return success;
}

QList<Workspace> WorkspaceRepository::listAll(QString* error) const {
    return readWorkspaces(false, error);
}

QList<Workspace> WorkspaceRepository::listAll(bool includeArchived, QString* error) const {
    return readWorkspaces(includeArchived, error);
}

QList<Workspace> WorkspaceRepository::readWorkspaces(bool includeArchived, QString* error) const {
    QList<Workspace> workspaces;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return workspaces;
    }

    QSqlQuery query(m_database->database());
    query.prepare(selectStatement(includeArchived));
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return workspaces;
    }

    while (query.next()) {
        workspaces.append(workspaceFromQuery(query));
    }

    return workspaces;
}

QList<Workspace> WorkspaceRepository::search(const QString& text, bool includeArchived,
                                             QString* error) const {
    const QString needle = text.trimmed();
    if (needle.isEmpty()) {
        return listAll(includeArchived, error);
    }

    QList<Workspace> matches;
    // Qt's case-insensitive comparison also folds accented characters, unlike SQLite LIKE.
    for (const Workspace& workspace : readWorkspaces(includeArchived, error)) {
        if (workspace.name.contains(needle, Qt::CaseInsensitive) ||
            workspace.description.contains(needle, Qt::CaseInsensitive) ||
            workspace.tags.join(QStringLiteral(" ")).contains(needle, Qt::CaseInsensitive)) {
            matches.append(workspace);
        }
    }
    return matches;
}

std::optional<Workspace> WorkspaceRepository::create(const QString& name,
                                                     const QString& description, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return std::nullopt;
    }

    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty()) {
        setError(error, QStringLiteral("The workspace name cannot be empty."));
        return std::nullopt;
    }

    Workspace workspace;
    workspace.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    workspace.name = cleanName;
    workspace.description =
        description.trimmed().isNull() ? QStringLiteral("") : description.trimmed();
    workspace.iconName = QStringLiteral("");
    workspace.accentColor = QStringLiteral("");
    workspace.tags = QStringList();
    workspace.favorite = false;
    workspace.archived = false;
    workspace.sortOrder = 0;
    workspace.createdAt = QDateTime::currentDateTimeUtc();
    workspace.updatedAt = workspace.createdAt;

    if (!insertWorkspace(workspace, error)) {
        return std::nullopt;
    }

    return workspace;
}

bool WorkspaceRepository::insertWorkspace(const Workspace& workspace, QString* error) const {
    QSqlQuery query(m_database->database());
    const QString insertStatement = QStringLiteral(
        "INSERT INTO workspaces (id, name, description, created_at, icon_name, accent_color, "
        "tags, favorite, archived, sort_order, updated_at) "
        "VALUES (:id, :name, :description, :created_at, :icon_name, :accent_color, :tags, "
        ":favorite, :archived, :sort_order, :updated_at)");
    query.prepare(insertStatement);
    query.bindValue(QStringLiteral(":id"), workspace.id);
    query.bindValue(QStringLiteral(":name"), workspace.name);
    query.bindValue(QStringLiteral(":description"), nonNull(workspace.description));
    query.bindValue(QStringLiteral(":created_at"), workspace.createdAt.toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":icon_name"), nonNull(workspace.iconName));
    query.bindValue(QStringLiteral(":accent_color"), nonNull(workspace.accentColor));
    query.bindValue(QStringLiteral(":tags"), tagsToJson(workspace.tags));
    query.bindValue(QStringLiteral(":favorite"), workspace.favorite ? 1 : 0);
    query.bindValue(QStringLiteral(":archived"), workspace.archived ? 1 : 0);
    query.bindValue(QStringLiteral(":sort_order"), workspace.sortOrder);
    query.bindValue(QStringLiteral(":updated_at"), workspace.updatedAt.toString(Qt::ISODateWithMs));

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::update(const Workspace& workspace, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }

    const QString cleanName = workspace.name.trimmed();
    if (cleanName.isEmpty()) {
        setError(error, QStringLiteral("The workspace name cannot be empty."));
        return false;
    }

    QSqlQuery query(m_database->database());
    query.prepare(
        QStringLiteral("UPDATE workspaces SET name = :name, description = :description, "
                       "icon_name = :icon_name, accent_color = :accent_color, tags = :tags, "
                       "favorite = :favorite, archived = :archived, sort_order = :sort_order, "
                       "updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":name"), cleanName);
    query.bindValue(QStringLiteral(":description"), nonNull(workspace.description.trimmed()));
    query.bindValue(QStringLiteral(":icon_name"), nonNull(workspace.iconName));
    query.bindValue(QStringLiteral(":accent_color"), nonNull(workspace.accentColor));
    query.bindValue(QStringLiteral(":tags"), tagsToJson(workspace.tags));
    query.bindValue(QStringLiteral(":favorite"), workspace.favorite ? 1 : 0);
    query.bindValue(QStringLiteral(":archived"), workspace.archived ? 1 : 0);
    query.bindValue(QStringLiteral(":sort_order"), workspace.sortOrder);
    query.bindValue(QStringLiteral(":updated_at"),
                    QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), workspace.id);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified workspace no longer exists."));
        return false;
    }
    return true;
}

std::optional<Workspace> WorkspaceRepository::duplicate(const QString& id, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return std::nullopt;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return std::nullopt;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("SELECT %1 FROM workspaces WHERE id = :id")
                      .arg(QString::fromLatin1(workspaceColumns)));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return std::nullopt;
    }
    if (!query.next()) {
        database.rollback();
        setError(error, QStringLiteral("The specified workspace no longer exists."));
        return std::nullopt;
    }

    Workspace copy = workspaceFromQuery(query);
    query.finish();
    copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    copy.createdAt = QDateTime::currentDateTimeUtc();
    copy.updatedAt = copy.createdAt;

    QString insertError;
    if (!insertWorkspace(copy, &insertError)) {
        database.rollback();
        setError(error, insertError);
        return std::nullopt;
    }
    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return std::nullopt;
    }
    return copy;
}

bool WorkspaceRepository::setArchived(const QString& id, bool archived, QString* error) {
    return setFlag(id, QStringLiteral("archived"), archived, error);
}

bool WorkspaceRepository::setFavorite(const QString& id, bool favorite, QString* error) {
    return setFlag(id, QStringLiteral("favorite"), favorite, error);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - public API signature kept stable
bool WorkspaceRepository::setFlag(const QString& id, const QString& column, bool value,
                                  QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }

    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("UPDATE workspaces SET %1 = :value, updated_at = :updated_at "
                                 "WHERE id = :id")
                      .arg(column));
    query.bindValue(QStringLiteral(":value"), value ? 1 : 0);
    query.bindValue(QStringLiteral(":updated_at"),
                    QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified workspace no longer exists."));
        return false;
    }
    return true;
}

bool WorkspaceRepository::reorder(const QStringList& ids, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }

    if (ids.isEmpty() || QSet<QString>(ids.cbegin(), ids.cend()).size() != ids.size()) {
        setError(error,
                 QStringLiteral("The provided order contains duplicate or empty identifiers."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("UPDATE workspaces SET sort_order = :sort_order WHERE id = :id"));
    for (qsizetype index = 0; index < ids.size(); ++index) {
        query.bindValue(QStringLiteral(":sort_order"), static_cast<int>(index));
        query.bindValue(QStringLiteral(":id"), ids.at(index));
        if (!query.exec()) {
            const QString message = query.lastError().text();
            database.rollback();
            setError(error, message);
            return false;
        }
        if (query.numRowsAffected() == 0) {
            database.rollback();
            setError(error, QStringLiteral("The specified workspace no longer exists."));
            return false;
        }
    }

    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

bool WorkspaceRepository::remove(const QString& id, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM workspaces WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }

    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified workspace no longer exists."));
        return false;
    }

    return true;
}

bool WorkspaceRepository::importWorkspaceData(const Workspace& workspace,
                                              const QList<LaunchEntry>& launchEntries,
                                              const std::optional<WindowLayout>& windowLayout,
                                              const QList<Automation>& automations,
                                              QString* error) {
    return importWorkspaceData(workspace, launchEntries, windowLayout, automations, {}, {}, error);
}

bool WorkspaceRepository::importWorkspaceData(
    const Workspace& workspace, const QList<LaunchEntry>& launchEntries,
    const std::optional<WindowLayout>& windowLayout, const QList<Automation>& automations,
    const QList<LayoutProfile>& profiles, const QList<UserMatchRule>& userRules, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }

    QString failure;
    bool success = insertWorkspace(workspace, &failure);
    for (const LaunchEntry& entry : launchEntries) {
        if (!success) {
            break;
        }
        success = insertLaunchEntry(entry, workspace.id, &failure);
    }
    if (success && windowLayout.has_value()) {
        success = insertWindowLayout(*windowLayout, workspace.id, &failure);
    }
    for (const Automation& automation : automations) {
        if (!success) {
            break;
        }
        success = insertAutomation(automation, workspace.id, &failure);
    }
    for (const LayoutProfile& profile : profiles) {
        if (!success) {
            break;
        }
        success = insertProfile(profile, workspace.id, &failure);
    }
    for (const UserMatchRule& rule : userRules) {
        if (!success) {
            break;
        }
        success = insertUserRule(rule, workspace.id, &failure);
    }

    if (!success) {
        database.rollback();
        setError(error, failure);
        return false;
    }
    if (!database.commit()) {
        database.rollback();
        setError(error, database.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::insertLaunchEntry(const LaunchEntry& entry, const QString& workspaceId,
                                            QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "INSERT INTO launch_entries (id, workspace_id, desktop_id, path, arguments, "
        "working_directory, type, sort_order) "
        "VALUES (:id, :workspace_id, :desktop_id, :path, :arguments, :working_directory, :type, "
        ":sort_order)"));
    query.bindValue(QStringLiteral(":id"), entry.id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    query.bindValue(QStringLiteral(":desktop_id"), entry.desktopId);
    query.bindValue(QStringLiteral(":path"), nonNull(entry.path));
    query.bindValue(QStringLiteral(":arguments"), tagsToJson(entry.arguments));
    query.bindValue(QStringLiteral(":working_directory"), nonNull(entry.workingDirectory));
    query.bindValue(QStringLiteral(":type"), nonNull(entry.type));
    query.bindValue(QStringLiteral(":sort_order"), entry.sortOrder);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::insertWindowLayout(const WindowLayout& layout, const QString& workspaceId,
                                             QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("INSERT INTO window_layouts (id, workspace_id, name, windows, "
                                 "identity_version) "
                                 "VALUES (:id, :workspace_id, :name, :windows, 1)"));
    query.bindValue(QStringLiteral(":id"), layout.id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    query.bindValue(QStringLiteral(":name"), nonNull(layout.name));
    query.bindValue(QStringLiteral(":windows"), windowsToJson(layout.windows));

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::insertAutomation(const Automation& automation, const QString& workspaceId,
                                           QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path, "
        "trigger_interval_ms, consent_given, consent_revision, consent_revision_at_grant, "
        "granted_permissions, permissions_version) "
        "VALUES (:id, :workspace_id, :name, :trigger, :enabled, :actions, :trigger_path, "
        ":trigger_interval_ms, :consent_given, :consent_revision, :consent_revision_at_grant, "
        ":granted_permissions, :permissions_version)"));
    query.bindValue(QStringLiteral(":id"), automation.id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    query.bindValue(QStringLiteral(":name"), nonNull(automation.name));
    query.bindValue(QStringLiteral(":trigger"), nonNull(automation.trigger));
    query.bindValue(QStringLiteral(":enabled"), automation.enabled ? 1 : 0);
    query.bindValue(QStringLiteral(":actions"), actionsToJson(automation.actions));
    query.bindValue(QStringLiteral(":trigger_path"), nonNull(automation.triggerPath));
    query.bindValue(QStringLiteral(":trigger_interval_ms"), automation.triggerIntervalMs);
    query.bindValue(QStringLiteral(":consent_given"), automation.consentGiven ? 1 : 0);
    query.bindValue(QStringLiteral(":consent_revision"),
                    static_cast<qint64>(automation.consentRevision));
    query.bindValue(QStringLiteral(":consent_revision_at_grant"),
                    automation.consentRevisionAtGrant);
    query.bindValue(QStringLiteral(":granted_permissions"),
                    tagsToJson(automation.grantedPermissions));
    query.bindValue(QStringLiteral(":permissions_version"), automation.permissionsVersion);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    for (const AutomationVariable& source : automation.variables) {
        AutomationVariable variable = source;
        if (variable.id.isEmpty()) {
            variable.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        if (!insertVariable(automation.id, variable, error)) {
            return false;
        }
    }
    for (const AutomationCondition& source : automation.conditions) {
        AutomationCondition condition = source;
        if (condition.id.isEmpty()) {
            condition.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        condition.automationId = automation.id;
        if (!insertCondition(automation.id, condition, error)) {
            return false;
        }
    }
    return true;
}

bool WorkspaceRepository::insertProfile(const LayoutProfile& profile, const QString& workspaceId,
                                        QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "INSERT INTO layout_profiles (id, workspace_id, name, output_key, output_serial, width, "
        "height, scale_percent, is_default, rules, displays) "
        "VALUES (:id, :workspace_id, :name, :output_key, :output_serial, :width, :height, "
        ":scale_percent, :is_default, :rules, :displays)"));
    query.bindValue(QStringLiteral(":id"), profile.id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    query.bindValue(QStringLiteral(":name"), nonNull(profile.name));
    query.bindValue(QStringLiteral(":output_key"), nonNull(profile.outputKey));
    query.bindValue(QStringLiteral(":output_serial"), nonNull(profile.outputSerial));
    query.bindValue(QStringLiteral(":width"), profile.width);
    query.bindValue(QStringLiteral(":height"), profile.height);
    query.bindValue(QStringLiteral(":scale_percent"), profile.scalePercent);
    query.bindValue(QStringLiteral(":is_default"), profile.isDefault ? 1 : 0);
    query.bindValue(QStringLiteral(":rules"), windowsToJson(profile.rules));
    query.bindValue(QStringLiteral(":displays"), displaysToJson(profile.displays));

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::insertUserRule(const UserMatchRule& rule, const QString& workspaceId,
                                         QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "INSERT INTO match_rules (id, workspace_id, desktop_file_name, resource_class, "
        "window_role, normalized_title, output_name, enabled) "
        "VALUES (:id, :workspace_id, :desktop_file_name, :resource_class, :window_role, "
        ":normalized_title, :output_name, :enabled)"));
    query.bindValue(QStringLiteral(":id"), rule.id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    query.bindValue(QStringLiteral(":desktop_file_name"), nonNull(rule.desktopFileName));
    query.bindValue(QStringLiteral(":resource_class"), nonNull(rule.resourceClass));
    query.bindValue(QStringLiteral(":window_role"), nonNull(rule.windowRole));
    query.bindValue(QStringLiteral(":normalized_title"), nonNull(rule.normalizedTitle));
    query.bindValue(QStringLiteral(":output_name"), nonNull(rule.outputName));
    query.bindValue(QStringLiteral(":enabled"), rule.enabled ? 1 : 0);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

QList<LaunchEntry> WorkspaceRepository::launchEntries(const QString& workspaceId,
                                                      QString* error) const {
    QList<LaunchEntry> entries;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return entries;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "SELECT id, desktop_id, path, arguments, working_directory, type, sort_order "
        "FROM launch_entries WHERE workspace_id = :workspace_id ORDER BY sort_order"));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return entries;
    }
    while (query.next()) {
        LaunchEntry entry;
        entry.id = query.value(0).toString();
        entry.desktopId = query.value(1).toString();
        entry.path = query.value(2).toString();
        entry.arguments = tagsFromJson(query.value(3).toString());
        entry.workingDirectory = query.value(4).toString();
        entry.type = query.value(5).toString();
        entry.sortOrder = query.value(6).toInt();
        entries.append(entry);
    }
    return entries;
}

bool WorkspaceRepository::addLaunchEntry(const QString& workspaceId, const LaunchEntry& entry,
                                         QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    return insertLaunchEntry(entry, workspaceId, error);
}

bool WorkspaceRepository::updateLaunchEntry(const LaunchEntry& entry, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "UPDATE launch_entries SET desktop_id = :desktop_id, path = :path, arguments = :arguments, "
        "working_directory = :working_directory, type = :type, sort_order = :sort_order "
        "WHERE id = :id"));
    query.bindValue(QStringLiteral(":desktop_id"), nonNull(entry.desktopId));
    query.bindValue(QStringLiteral(":path"), nonNull(entry.path));
    query.bindValue(QStringLiteral(":arguments"), tagsToJson(entry.arguments));
    query.bindValue(QStringLiteral(":working_directory"), nonNull(entry.workingDirectory));
    query.bindValue(QStringLiteral(":type"), nonNull(entry.type));
    query.bindValue(QStringLiteral(":sort_order"), entry.sortOrder);
    query.bindValue(QStringLiteral(":id"), entry.id);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified action no longer exists."));
        return false;
    }
    return true;
}

bool WorkspaceRepository::removeLaunchEntry(const QString& id, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("DELETE FROM launch_entries WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified action no longer exists."));
        return false;
    }
    return true;
}

std::optional<WindowLayout> WorkspaceRepository::windowLayout(const QString& workspaceId,
                                                              QString* error) const {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return std::nullopt;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("SELECT id, name, windows FROM window_layouts "
                                 "WHERE workspace_id = :workspace_id LIMIT 1"));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return std::nullopt;
    }
    if (!query.next()) {
        return std::nullopt;
    }
    WindowLayout layout;
    layout.id = query.value(0).toString();
    layout.name = query.value(1).toString();
    layout.windows = windowsFromJson(query.value(2).toString());
    return layout;
}

bool WorkspaceRepository::saveWindowLayout(const QString& workspaceId, const WindowLayout& layout,
                                           QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM window_layouts WHERE workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    QString failure;
    if (!insertWindowLayout(layout, workspaceId, &failure)) {
        database.rollback();
        setError(error, failure);
        return false;
    }
    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

bool WorkspaceRepository::saveCapturedLayoutAndProfile(const QString& workspaceId,
                                                       const WindowLayout& layout,
                                                       const LayoutProfile& profile,
                                                       QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    if (profile.workspaceId != workspaceId) {
        setError(error, QStringLiteral("The profile does not belong to the specified workspace."));
        return false;
    }
    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM window_layouts WHERE workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }

    QString failure;
    if (!insertWindowLayout(layout, workspaceId, &failure)) {
        database.rollback();
        setError(error, failure);
        return false;
    }

    query.prepare(QStringLiteral(
        "DELETE FROM layout_profiles WHERE id = :id AND workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":id"), profile.id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }

    if (!insertProfile(profile, workspaceId, &failure)) {
        database.rollback();
        setError(error, failure);
        return false;
    }

    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

QList<Automation> WorkspaceRepository::automations(const QString& workspaceId,
                                                   QString* error) const {
    QList<Automation> automations;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return automations;
    }
    QSqlQuery query(m_database->database());
    query.prepare(
        QStringLiteral("SELECT %1 FROM automations WHERE workspace_id = :workspace_id ORDER BY id")
            .arg(QString::fromLatin1(automationColumns)));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return automations;
    }
    while (query.next()) {
        Automation automation;
        automation.id = query.value(0).toString();
        automation.workspaceId = query.value(1).toString();
        automation.name = query.value(2).toString();
        automation.trigger = query.value(3).toString();
        automation.enabled = query.value(4).toInt() != 0;
        automation.actions = actionsFromJson(query.value(5).toString());
        automation.triggerPath = query.value(6).toString();
        automation.triggerIntervalMs = query.value(7).toInt();
        automation.consentGiven = query.value(8).toInt() != 0;
        automation.consentRevision = static_cast<quint64>(query.value(9).toULongLong());
        automation.consentRevisionAtGrant = query.value(10).toLongLong();
        automation.grantedPermissions = tagsFromJson(query.value(11).toString());
        automation.permissionsVersion = query.value(12).toInt();
        automation.variables = variables(automation.id, error);
        automation.conditions = conditions(automation.id, error);
        automations.append(automation);
    }
    return automations;
}

bool WorkspaceRepository::saveAutomation(const Automation& automation, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }
    QSqlQuery query(database);
    // Variable/condition tables have ON DELETE CASCADE for the automation.
    query.prepare(
        QStringLiteral("DELETE FROM automations WHERE id = :id AND workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":id"), automation.id);
    query.bindValue(QStringLiteral(":workspace_id"), automation.workspaceId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    QString failure;
    if (!insertAutomation(automation, automation.workspaceId, &failure)) {
        database.rollback();
        setError(error, failure);
        return false;
    }
    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

QList<AutomationVariable> WorkspaceRepository::variables(const QString& automationId,
                                                         QString* error) const {
    QList<AutomationVariable> result;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return result;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("SELECT id, name, kind, value FROM automation_variables "
                                 "WHERE automation_id = :id ORDER BY name"));
    query.bindValue(QStringLiteral(":id"), automationId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return result;
    }
    while (query.next()) {
        AutomationVariable variable;
        variable.id = query.value(0).toString();
        variable.name = query.value(1).toString();
        variable.kind = automationVariableKindFromName(query.value(2).toString())
                            .value_or(AutomationVariableKind::Text);
        variable.value = query.value(3).toString();
        result.append(variable);
    }
    return result;
}

bool WorkspaceRepository::insertVariable(const QString& automationId,
                                         const AutomationVariable& variable, QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO automation_variables "
                                 "(id, automation_id, name, kind, value) "
                                 "VALUES (:id, :automation_id, :name, :kind, :value)"));
    query.bindValue(QStringLiteral(":id"), variable.id);
    query.bindValue(QStringLiteral(":automation_id"), automationId);
    query.bindValue(QStringLiteral(":name"), nonNull(variable.name));
    query.bindValue(QStringLiteral(":kind"), automationVariableKindName(variable.kind));
    query.bindValue(QStringLiteral(":value"), nonNull(variable.value));
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

QString WorkspaceRepository::saveVariable(const QString& automationId,
                                          const AutomationVariable& variable, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return {};
    }
    AutomationVariable stored = variable;
    stored.id =
        variable.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : variable.id;
    if (!insertVariable(automationId, stored, error)) {
        return {};
    }
    return stored.id;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - public API signature kept stable
bool WorkspaceRepository::removeVariable(const QString& automationId, const QString& id,
                                         QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("DELETE FROM automation_variables "
                                 "WHERE automation_id = :automation_id AND id = :id"));
    query.bindValue(QStringLiteral(":automation_id"), automationId);
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

QList<AutomationCondition> WorkspaceRepository::conditions(const QString& automationId,
                                                           QString* error) const {
    QList<AutomationCondition> result;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return result;
    }
    QSqlQuery query(m_database->database());
    query.prepare(
        QStringLiteral("SELECT id, automation_id, variable_name, op, value "
                       "FROM automation_conditions WHERE automation_id = :id ORDER BY id"));
    query.bindValue(QStringLiteral(":id"), automationId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return result;
    }
    while (query.next()) {
        AutomationCondition condition;
        condition.id = query.value(0).toString();
        condition.automationId = query.value(1).toString();
        condition.variableName = query.value(2).toString();
        condition.op = automationConditionOpFromName(query.value(3).toString())
                           .value_or(AutomationConditionOp::Equals);
        condition.value = query.value(4).toString();
        result.append(condition);
    }
    return result;
}

bool WorkspaceRepository::insertCondition(const QString& automationId,
                                          const AutomationCondition& condition,
                                          QString* error) const {
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO automation_conditions "
                                 "(id, automation_id, variable_name, op, value) "
                                 "VALUES (:id, :automation_id, :variable_name, :op, :value)"));
    query.bindValue(QStringLiteral(":id"), condition.id);
    query.bindValue(QStringLiteral(":automation_id"), automationId);
    query.bindValue(QStringLiteral(":variable_name"), nonNull(condition.variableName));
    query.bindValue(QStringLiteral(":op"), automationConditionOpName(condition.op));
    query.bindValue(QStringLiteral(":value"), nonNull(condition.value));
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

QString WorkspaceRepository::saveCondition(const QString& automationId,
                                           const AutomationCondition& condition, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return {};
    }
    AutomationCondition stored = condition;
    stored.id =
        condition.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : condition.id;
    stored.automationId = automationId;
    if (!insertCondition(automationId, stored, error)) {
        return {};
    }
    return stored.id;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - public API signature kept stable
bool WorkspaceRepository::removeCondition(const QString& automationId, const QString& id,
                                          QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("DELETE FROM automation_conditions "
                                 "WHERE automation_id = :automation_id AND id = :id"));
    query.bindValue(QStringLiteral(":automation_id"), automationId);
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

QList<LayoutProfile> WorkspaceRepository::profiles(const QString& workspaceId,
                                                   QString* error) const {
    QList<LayoutProfile> result;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return result;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "SELECT id, workspace_id, name, output_key, output_serial, width, height, scale_percent, "
        "is_default, rules, displays FROM layout_profiles WHERE workspace_id = :workspace_id "
        "ORDER BY id"));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return result;
    }
    while (query.next()) {
        LayoutProfile profile;
        profile.id = query.value(0).toString();
        profile.workspaceId = query.value(1).toString();
        profile.name = query.value(2).toString();
        profile.outputKey = query.value(3).toString();
        profile.outputSerial = query.value(4).toString();
        profile.width = query.value(5).toInt();
        profile.height = query.value(6).toInt();
        profile.scalePercent = query.value(7).toInt();
        profile.isDefault = query.value(8).toInt() != 0;
        profile.rules = windowsFromJson(query.value(9).toString());
        const QString displaysJson = query.value(10).toString();
        const std::optional<QList<DisplaySnapshot>> parsedDisplays = displaysFromJson(displaysJson);
        if (!parsedDisplays.has_value()) {
            setError(error,
                     QStringLiteral("Profile with invalid display data: %1").arg(profile.id));
            return {};
        }
        profile.displays = *parsedDisplays;
        if (profile.displays.isEmpty()) {
            const bool hasLegacyScalars = !profile.outputKey.isEmpty() ||
                                          !profile.outputSerial.isEmpty() || profile.width > 0 ||
                                          profile.height > 0;
            if (hasLegacyScalars) {
                profile.displays.append(legacyDisplaySnapshot(profile));
            }
        }
        result.append(profile);
    }
    return result;
}

bool WorkspaceRepository::saveProfile(const LayoutProfile& profile, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "DELETE FROM layout_profiles WHERE id = :id AND workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":id"), profile.id);
    query.bindValue(QStringLiteral(":workspace_id"), profile.workspaceId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    QString failure;
    if (!insertProfile(profile, profile.workspaceId, &failure)) {
        database.rollback();
        setError(error, failure);
        return false;
    }
    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - public API signature kept stable
bool WorkspaceRepository::removeProfile(const QString& workspaceId, const QString& id,
                                        QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "DELETE FROM layout_profiles WHERE id = :id AND workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":id"), id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified profile no longer exists."));
        return false;
    }
    return true;
}

QList<UserMatchRule> WorkspaceRepository::userRules(const QString& workspaceId,
                                                    QString* error) const {
    QList<UserMatchRule> result;
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return result;
    }
    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral(
        "SELECT id, workspace_id, desktop_file_name, resource_class, window_role, "
        "normalized_title, "
        "output_name, enabled FROM match_rules WHERE workspace_id = :workspace_id ORDER BY id"));
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return result;
    }
    while (query.next()) {
        UserMatchRule rule;
        rule.id = query.value(0).toString();
        rule.workspaceId = query.value(1).toString();
        rule.desktopFileName = query.value(2).toString();
        rule.resourceClass = query.value(3).toString();
        rule.windowRole = query.value(4).toString();
        rule.normalizedTitle = query.value(5).toString();
        rule.outputName = query.value(6).toString();
        rule.enabled = query.value(7).toInt() != 0;
        result.append(rule);
    }
    return result;
}

bool WorkspaceRepository::saveUserRule(const UserMatchRule& rule, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }
    QSqlQuery query(database);
    query.prepare(
        QStringLiteral("DELETE FROM match_rules WHERE id = :id AND workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":id"), rule.id);
    query.bindValue(QStringLiteral(":workspace_id"), rule.workspaceId);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    QString failure;
    if (!insertUserRule(rule, rule.workspaceId, &failure)) {
        database.rollback();
        setError(error, failure);
        return false;
    }
    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - public API signature kept stable
bool WorkspaceRepository::removeUserRule(const QString& workspaceId, const QString& id,
                                         QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }
    QSqlQuery query(m_database->database());
    query.prepare(
        QStringLiteral("DELETE FROM match_rules WHERE id = :id AND workspace_id = :workspace_id"));
    query.bindValue(QStringLiteral(":id"), id);
    query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("The specified rule no longer exists."));
        return false;
    }
    return true;
}

bool WorkspaceRepository::saveLayoutDraft(const QString& workspaceId,
                                          const QList<LayoutProfile>& profiles,
                                          const QList<UserMatchRule>& rules, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("The database has not been initialized yet."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }

    // A foreign id never deletes the original record: DELETE and INSERT are always scoped to the
    // workspace.
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM layout_profiles "
                                 "WHERE id = :id AND workspace_id = :workspace_id"));
    for (const LayoutProfile& profile : profiles) {
        query.bindValue(QStringLiteral(":id"), profile.id);
        query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            database.rollback();
            setError(error, message);
            return false;
        }
    }
    query.prepare(QStringLiteral("DELETE FROM match_rules "
                                 "WHERE id = :id AND workspace_id = :workspace_id"));
    for (const UserMatchRule& rule : rules) {
        query.bindValue(QStringLiteral(":id"), rule.id);
        query.bindValue(QStringLiteral(":workspace_id"), workspaceId);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            database.rollback();
            setError(error, message);
            return false;
        }
    }

    QString failure;
    bool success = true;
    for (const LayoutProfile& profile : profiles) {
        if (!insertProfile(profile, workspaceId, &failure)) {
            success = false;
            break;
        }
    }
    for (const UserMatchRule& rule : rules) {
        if (!success) {
            break;
        }
        success = insertUserRule(rule, workspaceId, &failure);
    }
    if (!success) {
        database.rollback();
        setError(error, failure);
        return false;
    }
    if (!database.commit()) {
        const QString message = database.lastError().text();
        database.rollback();
        setError(error, message);
        return false;
    }
    return true;
}

void WorkspaceRepository::setError(QString* target, const QString& message) {
    if (target != nullptr) {
        *target = message;
    }
}
