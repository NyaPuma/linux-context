#include "workspace_list_model.h"

#include "application/workspace_serializer.h"

#include <QByteArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <QVariantMap>
#include <limits>
#include <utility>

namespace {

bool validEntryType(const QString& type) {
    static const QStringList types{QStringLiteral("application"), QStringLiteral("file"),
                                   QStringLiteral("url")};
    return types.contains(type.trimmed().toLower());
}

bool validDesktopId(const QString& id) {
    static const QRegularExpression pattern(
        QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_.+@-]*\\.desktop$"));
    return !id.contains(QStringLiteral("..")) && pattern.match(id).hasMatch();
}

bool safeEntryText(const QString& value) {
    return !value.contains(u';') && !value.contains(u'|') && !value.contains(u'`') &&
           !value.contains(QStringLiteral("$(")) && !value.contains(u'\n');
}

bool validLaunchEntryData(const QString& desktopId, const QString& path,
                          const QStringList& arguments, const QString& workingDirectory,
                          const QString& type, int sortOrder, QString* error) {
    const auto reject = [error](const QString& message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    const QString cleanType = type.trimmed().toLower();
    if (!validEntryType(cleanType)) {
        return reject(QStringLiteral("Tipo de acção inválido (application, file ou url)."));
    }
    if (sortOrder < 0) {
        return reject(QStringLiteral("A ordem da acção não pode ser negativa."));
    }
    if (cleanType == QStringLiteral("application") && !validDesktopId(desktopId.trimmed())) {
        return reject(QStringLiteral("ID .desktop inválido."));
    }
    if (cleanType != QStringLiteral("application") &&
        (path.trimmed().isEmpty() || path.contains(QStringLiteral("..")) || !safeEntryText(path))) {
        return reject(QStringLiteral("Caminho ou URL inválido."));
    }
    if (cleanType == QStringLiteral("url")) {
        const QUrl url(path, QUrl::TolerantMode);
        static const QStringList schemes{QStringLiteral("http"), QStringLiteral("https"),
                                         QStringLiteral("mailto"), QStringLiteral("file")};
        if (!url.isValid() || !schemes.contains(url.scheme())) {
            return reject(QStringLiteral("O URL indicado não é suportado."));
        }
    }
    if (workingDirectory.contains(QStringLiteral("..")) || !safeEntryText(workingDirectory)) {
        return reject(QStringLiteral("Pasta de trabalho inválida."));
    }
    for (const QString& argument : arguments) {
        if (!safeEntryText(argument)) {
            return reject(QStringLiteral("Um argumento contém um carácter de shell."));
        }
    }
    return true;
}

bool rejectRule(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

bool safeRuleText(const QString& value) {
    return safeEntryText(value) && !value.contains(QStringLiteral(".."));
}

bool safeRuleFields(const QVariantMap& object, const QStringList& keys, QString* error) {
    for (const QString& key : keys) {
        if (object.contains(key) && object.value(key).typeId() != QMetaType::QString) {
            return rejectRule(error, QStringLiteral("Campo '%1' inválido.").arg(key));
        }
        if (!safeRuleText(object.value(key).toString())) {
            return rejectRule(error,
                              QStringLiteral("Campo '%1' contém texto não seguro.").arg(key));
        }
    }
    return true;
}

bool readIntField(const QVariantMap& object, const QString& key, int minimum, int* target,
                  QString* error) {
    bool ok = false;
    const int value = object.value(key).toInt(&ok);
    if (!ok || value < minimum) {
        return rejectRule(error, QStringLiteral("Campo '%1' inválido.").arg(key));
    }
    *target = value;
    return true;
}

bool readBoolField(const QVariantMap& object, const QString& key, bool* target, QString* error) {
    const QVariant value = object.value(key);
    if (!value.isValid()) {
        return true;
    }
    if (value.typeId() != QMetaType::Bool) {
        return rejectRule(error, QStringLiteral("Campo '%1' inválido.").arg(key));
    }
    *target = value.toBool();
    return true;
}

QVariantMap selectorToMap(const WindowSelector& selector) {
    return {{QStringLiteral("desktopFileName"), selector.desktopFileName},
            {QStringLiteral("resourceClass"), selector.resourceClass},
            {QStringLiteral("resourceName"), selector.resourceName},
            {QStringLiteral("windowRole"), selector.windowRole},
            {QStringLiteral("normalizedTitle"), selector.normalizedTitle},
            {QStringLiteral("titleKey"), selector.titleKey},
            {QStringLiteral("outputName"), selector.outputName},
            {QStringLiteral("outputSerial"), selector.outputSerial},
            {QStringLiteral("legacyWindowId"), selector.legacyWindowId},
            {QStringLiteral("userRuleId"), selector.userRuleId},
            {QStringLiteral("normalWindow"), selector.normalWindow},
            {QStringLiteral("transient"), selector.transient},
            {QStringLiteral("ordinal"), selector.ordinal}};
}

bool readSelector(const QVariantMap& value, WindowSelector* selector, QString* error) {
    static const QHash<QString, QString WindowSelector::*> fields{
        {QStringLiteral("desktopFileName"), &WindowSelector::desktopFileName},
        {QStringLiteral("resourceClass"), &WindowSelector::resourceClass},
        {QStringLiteral("resourceName"), &WindowSelector::resourceName},
        {QStringLiteral("windowRole"), &WindowSelector::windowRole},
        {QStringLiteral("normalizedTitle"), &WindowSelector::normalizedTitle},
        {QStringLiteral("titleKey"), &WindowSelector::titleKey},
        {QStringLiteral("outputName"), &WindowSelector::outputName},
        {QStringLiteral("outputSerial"), &WindowSelector::outputSerial},
        {QStringLiteral("legacyWindowId"), &WindowSelector::legacyWindowId},
        {QStringLiteral("userRuleId"), &WindowSelector::userRuleId}};
    if (!safeRuleFields(value, fields.keys(), error) ||
        !readBoolField(value, QStringLiteral("normalWindow"), &selector->normalWindow, error) ||
        !readBoolField(value, QStringLiteral("transient"), &selector->transient, error)) {
        return false;
    }
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        selector->*it.value() = value.value(it.key()).toString();
    }
    if (value.contains(QStringLiteral("ordinal")) &&
        !readIntField(value, QStringLiteral("ordinal"), -1, &selector->ordinal, error)) {
        return false;
    }
    return true;
}

QVariantMap windowRuleToMap(const WindowRule& rule) {
    return {{QStringLiteral("windowId"), rule.windowId},
            {QStringLiteral("selector"), selectorToMap(rule.selector)},
            {QStringLiteral("x"), rule.x},
            {QStringLiteral("y"), rule.y},
            {QStringLiteral("width"), rule.width},
            {QStringLiteral("height"), rule.height},
            {QStringLiteral("desktop"), rule.desktop},
            {QStringLiteral("screen"), rule.screen}};
}

bool readWindowRule(const QVariant& value, WindowRule* rule, QString* error) {
    const QVariantMap object = value.toMap();
    if (!value.isValid() || value.typeId() != QMetaType::QVariantMap) {
        return rejectRule(error, QStringLiteral("Cada regra tem de ser um objecto."));
    }
    if (!safeRuleFields(object, {QStringLiteral("windowId")}, error)) {
        return false;
    }
    rule->windowId = object.value(QStringLiteral("windowId")).toString();
    const QVariant selector = object.value(QStringLiteral("selector"));
    if (selector.isValid()) {
        if (selector.typeId() != QMetaType::QVariantMap) {
            return rejectRule(error, QStringLiteral("O selector da regra tem de ser um objecto."));
        }
        if (!readSelector(selector.toMap(), &rule->selector, error)) {
            return false;
        }
    }
    return readIntField(object, QStringLiteral("x"), std::numeric_limits<int>::min(), &rule->x,
                        error) &&
           readIntField(object, QStringLiteral("y"), std::numeric_limits<int>::min(), &rule->y,
                        error) &&
           readIntField(object, QStringLiteral("width"), 0, &rule->width, error) &&
           readIntField(object, QStringLiteral("height"), 0, &rule->height, error) &&
           readIntField(object, QStringLiteral("desktop"), -1, &rule->desktop, error) &&
           readIntField(object, QStringLiteral("screen"), -1, &rule->screen, error);
}

QVariantMap displayToMap(const DisplaySnapshot& display) {
    return {{QStringLiteral("name"), display.name},
            {QStringLiteral("serialNumber"), display.serialNumber},
            {QStringLiteral("width"), display.width},
            {QStringLiteral("height"), display.height},
            {QStringLiteral("scalePercent"), display.scalePercent},
            {QStringLiteral("logicalOriginX"), display.logicalOriginX},
            {QStringLiteral("logicalOriginY"), display.logicalOriginY},
            {QStringLiteral("hasLogicalOrigin"), display.hasLogicalOrigin}};
}

bool readDisplay(const QVariant& value, DisplaySnapshot* display, QString* error) {
    if (!value.isValid() || value.typeId() != QMetaType::QVariantMap) {
        return rejectRule(error, QStringLiteral("Cada monitor tem de ser um objecto."));
    }
    const QVariantMap object = value.toMap();
    if (!safeRuleFields(object, {QStringLiteral("name"), QStringLiteral("serialNumber")}, error)) {
        return false;
    }
    display->name = object.value(QStringLiteral("name")).toString();
    display->serialNumber = object.value(QStringLiteral("serialNumber")).toString();
    if (!readIntField(object, QStringLiteral("width"), 0, &display->width, error) ||
        !readIntField(object, QStringLiteral("height"), 0, &display->height, error) ||
        !readIntField(object, QStringLiteral("scalePercent"), 1, &display->scalePercent, error)) {
        return false;
    }
    if (object.contains(QStringLiteral("logicalOriginX")) &&
        !readIntField(object, QStringLiteral("logicalOriginX"), std::numeric_limits<int>::min(),
                      &display->logicalOriginX, error)) {
        return false;
    }
    if (object.contains(QStringLiteral("logicalOriginY")) &&
        !readIntField(object, QStringLiteral("logicalOriginY"), std::numeric_limits<int>::min(),
                      &display->logicalOriginY, error)) {
        return false;
    }
    if (object.contains(QStringLiteral("hasLogicalOrigin")) &&
        !readBoolField(object, QStringLiteral("hasLogicalOrigin"), &display->hasLogicalOrigin,
                       error)) {
        return false;
    }
    if (!display->serialNumber.isEmpty() || !display->name.isEmpty()) {
        if (display->width <= 0 || display->height <= 0 || display->scalePercent <= 0) {
            return rejectRule(error, QStringLiteral("Geometria do monitor inválida."));
        }
    }
    return true;
}

QList<DisplaySnapshot> normalizedProfileDisplaysForUi(const LayoutProfile& profile) {
    if (!profile.displays.isEmpty()) {
        return profile.displays;
    }
    const DisplaySnapshot legacy = legacyDisplaySnapshot(profile);
    if (legacy.serialNumber.isEmpty() && legacy.name.isEmpty()) {
        return {};
    }
    if (legacy.width <= 0 || legacy.height <= 0 || legacy.scalePercent <= 0) {
        return {};
    }
    return {legacy};
}

QVariantMap profileToMap(const LayoutProfile& profile) {
    QVariantList rules;
    for (const WindowRule& rule : profile.rules) {
        rules.append(windowRuleToMap(rule));
    }
    const QList<DisplaySnapshot> displays = normalizedProfileDisplaysForUi(profile);
    QVariantList displayMaps;
    bool identityByNameOnly = !displays.isEmpty();
    bool legacy = !displays.isEmpty();
    for (const DisplaySnapshot& display : displays) {
        displayMaps.append(displayToMap(display));
        identityByNameOnly = identityByNameOnly && display.serialNumber.isEmpty();
        legacy = legacy && !display.hasLogicalOrigin;
    }
    return {{QStringLiteral("id"), profile.id},
            {QStringLiteral("workspaceId"), profile.workspaceId},
            {QStringLiteral("name"), profile.name},
            {QStringLiteral("outputKey"), profile.outputKey},
            {QStringLiteral("outputSerial"), profile.outputSerial},
            {QStringLiteral("width"), profile.width},
            {QStringLiteral("height"), profile.height},
            {QStringLiteral("scalePercent"), profile.scalePercent},
            {QStringLiteral("isDefault"), profile.isDefault},
            {QStringLiteral("rules"), rules},
            {QStringLiteral("displays"), displayMaps},
            {QStringLiteral("displayCount"), displayMaps.size()},
            {QStringLiteral("legacy"), legacy},
            {QStringLiteral("identityByNameOnly"), identityByNameOnly}};
}

QVariantMap userRuleToMap(const UserMatchRule& rule) {
    return {{QStringLiteral("id"), rule.id},
            {QStringLiteral("workspaceId"), rule.workspaceId},
            {QStringLiteral("desktopFileName"), rule.desktopFileName},
            {QStringLiteral("resourceClass"), rule.resourceClass},
            {QStringLiteral("windowRole"), rule.windowRole},
            {QStringLiteral("normalizedTitle"), rule.normalizedTitle},
            {QStringLiteral("outputName"), rule.outputName},
            {QStringLiteral("enabled"), rule.enabled}};
}

} // namespace

WorkspaceListModel::WorkspaceListModel(WorkspaceRepository* repository, QObject* parent)
    : QAbstractListModel(parent), m_repository(repository) {
    refresh();
}

int WorkspaceListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_workspaces.size());
}

QVariant WorkspaceListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_workspaces.size()) {
        return {};
    }

    const Workspace& workspace = m_workspaces.at(index.row());
    switch (role) {
    case WorkspaceIdRole:
        return workspace.id;
    case NameRole:
        return workspace.name;
    case DescriptionRole:
        return workspace.description;
    case CreatedAtRole:
        return workspace.createdAt;
    case IconNameRole:
        return workspace.iconName;
    case AccentColorRole:
        return workspace.accentColor;
    case TagsRole:
        return workspace.tags;
    case FavoriteRole:
        return workspace.favorite;
    case ArchivedRole:
        return workspace.archived;
    case SortOrderRole:
        return workspace.sortOrder;
    default:
        return {};
    }
}

QHash<int, QByteArray> WorkspaceListModel::roleNames() const {
    return {{WorkspaceIdRole, "workspaceId"},
            {NameRole, "name"},
            {DescriptionRole, "description"},
            {CreatedAtRole, "createdAt"},
            {IconNameRole, "iconName"},
            {AccentColorRole, "accentColor"},
            {TagsRole, "tags"},
            {FavoriteRole, "favorite"},
            {ArchivedRole, "archived"},
            {SortOrderRole, "sortOrder"}};
}

int WorkspaceListModel::count() const {
    return static_cast<int>(m_workspaces.size());
}

int WorkspaceListModel::totalCount() const {
    return m_totalCount;
}

QVariantList WorkspaceListModel::favoriteWorkspaces() const {
    return m_favoriteWorkspaces;
}

QString WorkspaceListModel::errorMessage() const {
    return m_errorMessage;
}

bool WorkspaceListModel::showArchived() const {
    return m_showArchived;
}

void WorkspaceListModel::setShowArchived(bool showArchived) {
    if (m_showArchived == showArchived) {
        return;
    }
    m_showArchived = showArchived;
    Q_EMIT showArchivedChanged();
    refresh();
}

bool WorkspaceListModel::createWorkspace(const QString& name, const QString& description) {
    QString error;
    if (!m_repository->create(name, description, &error).has_value()) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::updateWorkspace(const QString& id, const QString& name,
                                         const QString& description, const QStringList& tags,
                                         const QString& iconName, const QString& accentColor) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }
    const QString cleanIcon = iconName.trimmed();
    const QString cleanColor = accentColor.trimmed();
    if (!WorkspaceSerializer::validIconName(cleanIcon) ||
        !WorkspaceSerializer::validAccentColor(cleanColor)) {
        setErrorMessage(QStringLiteral(
            "Ícone ou cor inválidos. Usa um nome de ícone simples e uma cor como #3daee9."));
        return false;
    }

    Workspace changed = m_workspaces.at(row);
    changed.name = name;
    changed.description = description;
    changed.iconName = cleanIcon;
    changed.accentColor = cleanColor;
    changed.tags.clear();
    for (const QString& tag : tags) {
        const QString cleanTag = tag.trimmed();
        if (!cleanTag.isEmpty()) {
            changed.tags.append(cleanTag);
        }
    }

    QString error;
    if (!m_repository->update(changed, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::duplicateWorkspace(const QString& id) {
    QString error;
    if (!m_repository->duplicate(id, &error).has_value()) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeWorkspace(const QString& id) {
    if (rowOf(id) < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }

    QString error;
    if (!m_repository->remove(id, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::archiveWorkspace(const QString& id, bool archived) {
    // Unarchiving targets a row that is hidden from the model by design.
    QString error;
    if (!m_repository->setArchived(id, archived, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::toggleFavorite(const QString& id) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }

    QString error;
    if (!m_repository->setFavorite(id, !m_workspaces.at(row).favorite, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::moveWorkspace(const QString& id, int direction) {
    const qsizetype row = rowOf(id);
    const qsizetype target = row + direction;
    if (row < 0 || (direction != -1 && direction != 1) || target < 0 ||
        target >= m_workspaces.size()) {
        setErrorMessage(QStringLiteral("O contexto não pode ser movido nessa direcção."));
        return false;
    }

    QStringList ids;
    for (const Workspace& workspace : m_workspaces) {
        ids.append(workspace.id);
    }
    std::swap(ids[row], ids[target]);

    QString error;
    if (!m_repository->reorder(ids, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

QVariantList WorkspaceListModel::launchEntries(const QString& workspaceId) {
    QVariantList result;
    if (m_repository == nullptr) {
        return result;
    }
    QString error;
    for (const LaunchEntry& entry : m_repository->launchEntries(workspaceId, &error)) {
        result.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                  {QStringLiteral("desktopId"), entry.desktopId},
                                  {QStringLiteral("path"), entry.path},
                                  {QStringLiteral("arguments"), entry.arguments},
                                  {QStringLiteral("workingDirectory"), entry.workingDirectory},
                                  {QStringLiteral("type"), entry.type},
                                  {QStringLiteral("sortOrder"), entry.sortOrder}});
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
    }
    return result;
}

bool WorkspaceListModel::addLaunchEntry(const QString& workspaceId, const QString& desktopId,
                                        const QString& path, const QStringList& arguments,
                                        const QString& workingDirectory, const QString& type,
                                        int sortOrder) {
    QString error;
    if (!validLaunchEntryData(desktopId, path, arguments, workingDirectory, type, sortOrder,
                              &error)) {
        setErrorMessage(error);
        return false;
    }
    LaunchEntry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.workspaceId = workspaceId;
    entry.desktopId = desktopId.trimmed();
    entry.path = path.trimmed();
    entry.arguments = arguments;
    entry.workingDirectory = workingDirectory.trimmed();
    entry.type = type.trimmed().toLower();
    entry.sortOrder = sortOrder;
    if (!m_repository->addLaunchEntry(workspaceId, entry, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::updateLaunchEntry(const QString& id, const QString& desktopId,
                                           const QString& path, const QStringList& arguments,
                                           const QString& workingDirectory, const QString& type,
                                           int sortOrder) {
    QString error;
    if (!validLaunchEntryData(desktopId, path, arguments, workingDirectory, type, sortOrder,
                              &error)) {
        setErrorMessage(error);
        return false;
    }
    LaunchEntry entry;
    entry.id = id;
    entry.desktopId = desktopId.trimmed();
    entry.path = path.trimmed();
    entry.arguments = arguments;
    entry.workingDirectory = workingDirectory.trimmed();
    entry.type = type.trimmed().toLower();
    entry.sortOrder = sortOrder;
    if (!m_repository->updateLaunchEntry(entry, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeLaunchEntry(const QString& id) {
    QString error;
    if (!m_repository->removeLaunchEntry(id, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

namespace {

bool readProfile(const QVariantMap& value, LayoutProfile* profile, QString* error) {
    const QString name = value.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty() || name.size() > 128 || !safeRuleText(name)) {
        return rejectRule(error, QStringLiteral("Nome do perfil inválido."));
    }
    profile->name = name;
    if (!safeRuleFields(value, {QStringLiteral("outputKey"), QStringLiteral("outputSerial")},
                        error)) {
        return false;
    }
    profile->outputKey = value.value(QStringLiteral("outputKey")).toString();
    profile->outputSerial = value.value(QStringLiteral("outputSerial")).toString();
    if (!readIntField(value, QStringLiteral("width"), 0, &profile->width, error) ||
        !readIntField(value, QStringLiteral("height"), 0, &profile->height, error) ||
        !readIntField(value, QStringLiteral("scalePercent"), 1, &profile->scalePercent, error)) {
        return false;
    }
    if (profile->scalePercent > 1000) {
        return rejectRule(error, QStringLiteral("Escala do perfil inválida."));
    }
    const QVariant isDefault = value.value(QStringLiteral("isDefault"));
    if (!isDefault.isValid() || isDefault.typeId() != QMetaType::Bool) {
        return rejectRule(error, QStringLiteral("Campo 'isDefault' inválido."));
    }
    profile->isDefault = isDefault.toBool();

    const QVariant rules = value.value(QStringLiteral("rules"));
    if (rules.isValid() && rules.typeId() != QMetaType::QVariantList) {
        return rejectRule(error, QStringLiteral("As regras do perfil têm de ser uma lista."));
    }
    profile->rules.clear();
    for (const QVariant& entry : rules.toList()) {
        WindowRule rule;
        if (!readWindowRule(entry, &rule, error)) {
            return false;
        }
        profile->rules.append(rule);
    }

    const QVariant displays = value.value(QStringLiteral("displays"));
    if (displays.isValid() && displays.typeId() != QMetaType::QVariantList) {
        return rejectRule(error, QStringLiteral("Os monitores do perfil têm de ser uma lista."));
    }
    profile->displays.clear();
    for (const QVariant& entry : displays.toList()) {
        DisplaySnapshot display;
        if (!readDisplay(entry, &display, error)) {
            return false;
        }
        profile->displays.append(display);
    }
    return true;
}

// Identificadores vindos da interface só são reutilizados se forem UUIDs já pertencentes ao
// contexto; qualquer outro valor é substituído por um UUID novo.
QString resolvedRecordId(const QVariant& rawId, const QStringList& existingIds) {
    const QString candidate = rawId.toString();
    if (QUuid::fromString(candidate).isNull()) {
        return QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    return existingIds.contains(candidate) ? candidate
                                           : QUuid::createUuid().toString(QUuid::WithoutBraces);
}

bool readUserRule(const QVariantMap& value, UserMatchRule* rule, QString* error) {
    if (!safeRuleFields(value,
                        {QStringLiteral("desktopFileName"), QStringLiteral("resourceClass"),
                         QStringLiteral("windowRole"), QStringLiteral("normalizedTitle"),
                         QStringLiteral("outputName")},
                        error)) {
        return false;
    }
    if (!value.contains(QStringLiteral("enabled"))) {
        return rejectRule(error, QStringLiteral("Campo 'enabled' em falta."));
    }
    if (!readBoolField(value, QStringLiteral("enabled"), &rule->enabled, error)) {
        return false;
    }
    rule->desktopFileName = value.value(QStringLiteral("desktopFileName")).toString();
    rule->resourceClass = value.value(QStringLiteral("resourceClass")).toString();
    rule->windowRole = value.value(QStringLiteral("windowRole")).toString();
    rule->normalizedTitle = value.value(QStringLiteral("normalizedTitle")).toString();
    rule->outputName = value.value(QStringLiteral("outputName")).toString();
    const QVariant id = value.value(QStringLiteral("id"));
    if (id.isValid() && id.typeId() != QMetaType::QString) {
        return rejectRule(error, QStringLiteral("Identificador da regra inválido."));
    }
    rule->id = id.toString();
    return true;
}

} // namespace

QVariantList WorkspaceListModel::profiles(const QString& workspaceId) {
    QVariantList result;
    if (m_repository == nullptr) {
        return result;
    }
    QString error;
    for (const LayoutProfile& profile : m_repository->profiles(workspaceId, &error)) {
        result.append(profileToMap(profile));
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
    }
    return result;
}

bool WorkspaceListModel::saveProfile(const QString& workspaceId, const QVariantMap& value) {
    if (m_repository == nullptr) {
        setErrorMessage(QStringLiteral("Serviço de dados indisponível."));
        return false;
    }
    QString error;
    LayoutProfile profile;
    if (!readProfile(value, &profile, &error)) {
        setErrorMessage(error);
        return false;
    }
    QStringList existingIds;
    for (const LayoutProfile& row : m_repository->profiles(workspaceId, &error)) {
        existingIds.append(row.id);
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
        return false;
    }
    profile.id = resolvedRecordId(value.value(QStringLiteral("id")), existingIds);
    // O workspace é sempre o da chamada: o cliente não pode guardar perfis noutro contexto.
    profile.workspaceId = workspaceId;
    if (!m_repository->saveProfile(profile, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeProfile(const QString& workspaceId, const QString& id) {
    QString error;
    if (!m_repository->removeProfile(workspaceId, id, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

QVariantList WorkspaceListModel::userRules(const QString& workspaceId) {
    QVariantList result;
    if (m_repository == nullptr) {
        return result;
    }
    QString error;
    for (const UserMatchRule& rule : m_repository->userRules(workspaceId, &error)) {
        result.append(userRuleToMap(rule));
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
    }
    return result;
}

bool WorkspaceListModel::saveUserRule(const QString& workspaceId, const QVariantMap& value) {
    if (m_repository == nullptr) {
        setErrorMessage(QStringLiteral("Serviço de dados indisponível."));
        return false;
    }
    QString error;
    UserMatchRule rule;
    if (!readUserRule(value, &rule, &error)) {
        setErrorMessage(error);
        return false;
    }
    QStringList existingIds;
    for (const UserMatchRule& row : m_repository->userRules(workspaceId, &error)) {
        existingIds.append(row.id);
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
        return false;
    }
    rule.id = resolvedRecordId(value.value(QStringLiteral("id")), existingIds);
    rule.workspaceId = workspaceId;
    if (!m_repository->saveUserRule(rule, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeUserRule(const QString& workspaceId, const QString& id) {
    QString error;
    if (!m_repository->removeUserRule(workspaceId, id, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::validateLayoutDraft(const QVariantList& profiles,
                                             const QVariantList& userRules) {
    QString error;
    for (const QVariant& value : profiles) {
        LayoutProfile profile;
        if (!readProfile(value.toMap(), &profile, &error)) {
            setErrorMessage(error);
            return false;
        }
    }
    for (const QVariant& value : userRules) {
        UserMatchRule rule;
        if (!readUserRule(value.toMap(), &rule, &error)) {
            setErrorMessage(error);
            return false;
        }
    }
    setErrorMessage({});
    setStatusMessage(QStringLiteral("Rascunho válido."));
    return true;
}

bool WorkspaceListModel::saveLayoutDraft(const QString& workspaceId, const QVariantList& profiles,
                                         const QVariantList& userRules) {
    if (!validateLayoutDraft(profiles, userRules)) {
        return false;
    }
    if (m_repository == nullptr) {
        setErrorMessage(QStringLiteral("Serviço de dados indisponível."));
        return false;
    }

    QString error;
    QStringList existingProfileIds;
    for (const LayoutProfile& row : m_repository->profiles(workspaceId, &error)) {
        existingProfileIds.append(row.id);
    }
    QStringList existingRuleIds;
    for (const UserMatchRule& row : m_repository->userRules(workspaceId, &error)) {
        existingRuleIds.append(row.id);
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
        return false;
    }

    QList<LayoutProfile> draftProfiles;
    for (const QVariant& value : profiles) {
        const QVariantMap map = value.toMap();
        LayoutProfile profile;
        if (!readProfile(map, &profile, &error)) {
            setErrorMessage(error);
            return false;
        }
        profile.id = resolvedRecordId(map.value(QStringLiteral("id")), existingProfileIds);
        profile.workspaceId = workspaceId;
        draftProfiles.append(profile);
    }
    QList<UserMatchRule> draftRules;
    for (const QVariant& value : userRules) {
        const QVariantMap map = value.toMap();
        UserMatchRule rule;
        if (!readUserRule(map, &rule, &error)) {
            setErrorMessage(error);
            return false;
        }
        rule.id = resolvedRecordId(map.value(QStringLiteral("id")), existingRuleIds);
        rule.workspaceId = workspaceId;
        draftRules.append(rule);
    }

    // Um selector só pode nomear regras presentes no rascunho: uma referência pendente faz o
    // WindowMatcher recair numa correspondência mais fraca sem aviso.
    QStringList draftRuleIds;
    for (const UserMatchRule& rule : draftRules) {
        draftRuleIds.append(rule.id);
    }
    for (const LayoutProfile& profile : draftProfiles) {
        for (const WindowRule& rule : profile.rules) {
            const QString& userRuleId = rule.selector.userRuleId;
            if (!userRuleId.isEmpty() && !draftRuleIds.contains(userRuleId)) {
                setErrorMessage(QStringLiteral(
                    "A regra de utilizador referenciada por um perfil não existe neste contexto."));
                return false;
            }
        }
    }

    if (!m_repository->saveLayoutDraft(workspaceId, draftProfiles, draftRules, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    setStatusMessage(QStringLiteral("Disposição guardada."));
    return true;
}

void WorkspaceListModel::setSearchFilter(const QString& text) {
    m_searchFilter = text.trimmed();
    refresh();
}

bool WorkspaceListModel::containsWorkspace(const QString& id) const {
    return m_allWorkspaces.contains(id);
}

QVariantMap WorkspaceListModel::workspaceInfo(const QString& id) const {
    const auto it = m_allWorkspaces.constFind(id);
    if (it == m_allWorkspaces.cend()) {
        return {};
    }

    const Workspace& workspace = it.value();
    return {{QStringLiteral("workspaceId"), workspace.id},
            {QStringLiteral("name"), workspace.name},
            {QStringLiteral("iconName"), workspace.iconName},
            {QStringLiteral("accentColor"), workspace.accentColor},
            {QStringLiteral("favorite"), workspace.favorite},
            {QStringLiteral("archived"), workspace.archived}};
}

QString WorkspaceListModel::statusMessage() const {
    return m_statusMessage;
}

bool WorkspaceListModel::exportWorkspaceToFile(const QString& id, const QUrl& fileUrl) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) {
        setErrorMessage(QStringLiteral("O ficheiro de destino tem de ser local."));
        return false;
    }

    QString error;
    const QList<LaunchEntry> entries = m_repository->launchEntries(id, &error);
    const std::optional<WindowLayout> layout = m_repository->windowLayout(id, &error);
    const QList<Automation> automations = m_repository->automations(id, &error);
    const QList<LayoutProfile> profiles = m_repository->profiles(id, &error);
    const QList<UserMatchRule> userRules = m_repository->userRules(id, &error);
    if (!error.isEmpty()) {
        setErrorMessage(error);
        return false;
    }

    const QJsonObject object = WorkspaceSerializer::exportWorkspace(
        m_workspaces.at(row), entries, layout, automations, profiles, userRules);
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Indented);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setErrorMessage(file.errorString());
        return false;
    }
    if (file.write(data) != data.size() || !file.commit()) {
        setErrorMessage(file.errorString());
        return false;
    }

    setErrorMessage({});
    setStatusMessage(QStringLiteral("Contexto exportado com sucesso."));
    return true;
}

bool WorkspaceListModel::importWorkspaceFromFile(const QUrl& fileUrl) {
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) {
        setErrorMessage(QStringLiteral("O ficheiro de importação tem de ser local."));
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setErrorMessage(file.errorString());
        return false;
    }
    if (file.size() > 1'048'576) {
        setErrorMessage(QStringLiteral("O ficheiro é demasiado grande (máximo 1 MiB)."));
        return false;
    }
    const QByteArray data = file.readAll();

    QString error;
    const auto imported = WorkspaceSerializer::importWorkspace(data, m_repository, &error);
    if (!imported.has_value()) {
        setErrorMessage(error.isEmpty() ? QStringLiteral("Ficheiro de importação inválido.")
                                        : error);
        return false;
    }

    refresh();
    setErrorMessage({});
    setStatusMessage(QStringLiteral("Contexto '%1' importado com sucesso.").arg(imported->name));
    return true;
}

void WorkspaceListModel::clearError() {
    setErrorMessage({});
    setStatusMessage({});
}

qsizetype WorkspaceListModel::rowOf(const QString& id) const {
    for (qsizetype row = 0; row < m_workspaces.size(); ++row) {
        if (m_workspaces.at(row).id == id) {
            return row;
        }
    }
    return -1;
}

void WorkspaceListModel::refresh() {
    QString allWorkspacesError;
    const QList<Workspace> allWorkspaces = m_repository->listAll(true, &allWorkspacesError);

    QString visibleWorkspacesError;
    QList<Workspace> workspaces;
    if (allWorkspacesError.isEmpty()) {
        if (m_searchFilter.isEmpty()) {
            for (const Workspace& workspace : allWorkspaces) {
                if (m_showArchived || !workspace.archived) {
                    workspaces.append(workspace);
                }
            }
        } else {
            workspaces =
                m_repository->search(m_searchFilter, m_showArchived, &visibleWorkspacesError);
        }
    }
    const QString error =
        allWorkspacesError.isEmpty() ? visibleWorkspacesError : allWorkspacesError;
    const int totalCount = allWorkspacesError.isEmpty() ? allWorkspaces.size() : m_totalCount;
    QVariantList favoriteWorkspaces;
    QHash<QString, Workspace> allWorkspacesById;
    if (allWorkspacesError.isEmpty()) {
        for (const Workspace& workspace : allWorkspaces) {
            allWorkspacesById.insert(workspace.id, workspace);
            if (workspace.favorite && (m_showArchived || !workspace.archived)) {
                favoriteWorkspaces.append(QVariantMap{
                    {QStringLiteral("workspaceId"), workspace.id},
                    {QStringLiteral("name"), workspace.name},
                    {QStringLiteral("iconName"), workspace.iconName},
                    {QStringLiteral("favorite"), workspace.favorite},
                });
            }
        }
    }

    const int previousCount = count();
    const int previousTotalCount = m_totalCount;
    const QVariantList previousFavoriteWorkspaces = m_favoriteWorkspaces;
    if (allWorkspacesError.isEmpty()) {
        m_allWorkspaces = std::move(allWorkspacesById);
        m_totalCount = totalCount;
        m_favoriteWorkspaces = favoriteWorkspaces;
    }
    beginResetModel();
    m_workspaces = workspaces;
    endResetModel();
    if (count() != previousCount) {
        Q_EMIT countChanged();
    }
    if (allWorkspacesError.isEmpty() && totalCount != previousTotalCount) {
        Q_EMIT totalCountChanged();
    }
    if (allWorkspacesError.isEmpty() && favoriteWorkspaces != previousFavoriteWorkspaces) {
        Q_EMIT favoriteWorkspacesChanged();
    }
    setErrorMessage(error);
}

void WorkspaceListModel::setErrorMessage(const QString& message) {
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    Q_EMIT errorMessageChanged();
    if (!message.isEmpty() && !m_statusMessage.isEmpty()) {
        setStatusMessage({});
    }
}

void WorkspaceListModel::setStatusMessage(const QString& message) {
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    Q_EMIT statusMessageChanged();
}
