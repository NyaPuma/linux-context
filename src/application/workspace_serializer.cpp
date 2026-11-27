#include "workspace_serializer.h"

#include "domain/automation_action.h"
#include "infrastructure/workspace_repository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <cmath>
#include <limits>

bool WorkspaceSerializer::validIconName(const QString& value) {
    if (value.isEmpty()) {
        return true;
    }
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_.+-]{0,63}$"));
    return pattern.match(value).hasMatch();
}

bool WorkspaceSerializer::validAccentColor(const QString& value) {
    if (value.isEmpty()) {
        return true;
    }
    static const QRegularExpression pattern(QStringLiteral("^#(?:[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$"));
    return pattern.match(value).hasMatch();
}

namespace {

constexpr auto formatIdentifier = "org.linuxcontext.workspace";
constexpr qsizetype maxImportBytes = 1'048'576;

bool invalid(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

QString fieldError(const QString& where, const QString& detail) {
    return QStringLiteral("%1: %2").arg(where, detail);
}

bool knownKeysOnly(const QJsonObject& object, const QStringList& keys, const QString& where,
                   QString* error) {
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (!keys.contains(it.key())) {
            return invalid(
                error, fieldError(where, QStringLiteral("chave desconhecida '%1'").arg(it.key())));
        }
    }
    return true;
}

bool hasKeys(const QJsonObject& object, const QStringList& keys, const QString& where,
             QString* error) {
    for (const QString& key : keys) {
        if (!object.contains(key)) {
            return invalid(error, fieldError(where, QStringLiteral("falta a chave '%1'").arg(key)));
        }
    }
    return true;
}

bool exactKeys(const QJsonObject& object, const QStringList& keys, const QString& where,
               QString* error) {
    return knownKeysOnly(object, keys, where, error) && hasKeys(object, keys, where, error);
}

bool isString(const QJsonObject& object, const QString& key, const QString& where, QString* error) {
    if (!object.value(key).isString()) {
        return invalid(error, fieldError(where, QStringLiteral("'%1' deve ser texto").arg(key)));
    }
    return true;
}

bool isBool(const QJsonObject& object, const QString& key, const QString& where, QString* error) {
    if (!object.value(key).isBool()) {
        return invalid(error, fieldError(where, QStringLiteral("'%1' deve ser booleano").arg(key)));
    }
    return true;
}

bool isInteger(const QJsonObject& object, const QString& key, const QString& where,
               QString* error) {
    const QJsonValue value = object.value(key);
    if (!value.isDouble()) {
        return invalid(error, fieldError(where, QStringLiteral("'%1' deve ser inteiro").arg(key)));
    }
    const double number = value.toDouble();
    if (!std::isfinite(number) || number != std::floor(number) ||
        number < static_cast<double>(std::numeric_limits<int>::min()) ||
        number > static_cast<double>(std::numeric_limits<int>::max())) {
        return invalid(error, fieldError(where, QStringLiteral("'%1' deve ser inteiro").arg(key)));
    }
    return true;
}

bool isArray(const QJsonObject& object, const QString& key, const QString& where, QString* error) {
    if (!object.value(key).isArray()) {
        return invalid(error,
                       fieldError(where, QStringLiteral("'%1' deve ser uma lista").arg(key)));
    }
    return true;
}

bool isTextArray(const QJsonObject& object, const QString& key, const QString& where,
                 QString* error) {
    if (!isArray(object, key, where, error)) {
        return false;
    }
    const QJsonArray array = object.value(key).toArray();
    for (const QJsonValue& value : array) {
        if (!value.isString()) {
            return invalid(error, fieldError(where, QStringLiteral("'%1' contém um valor que "
                                                                   "não é texto")
                                                        .arg(key)));
        }
    }
    return true;
}

bool isValidTimestamp(const QJsonObject& object, const QString& key, const QString& where,
                      QString* error) {
    if (!isString(object, key, where, error)) {
        return false;
    }
    if (!QDateTime::fromString(object.value(key).toString(), Qt::ISODateWithMs).isValid()) {
        return invalid(error,
                       fieldError(where, QStringLiteral("'%1' não é uma data ISO 8601").arg(key)));
    }
    return true;
}

QStringList arrayToStringList(const QJsonArray& array) {
    QStringList result;
    for (const QJsonValue& value : array) {
        result.append(value.toString());
    }
    return result;
}

bool safePath(const QString& path) {
    return !path.contains(QStringLiteral(".."));
}

bool safeArgument(const QString& argument) {
    return !argument.contains(u';') && !argument.contains(u'|') && !argument.contains(u'`') &&
           !argument.contains(QStringLiteral("$("));
}

bool validateEntry(const QJsonValue& value, QString* error) {
    const QString where = QStringLiteral("launchEntries");
    if (!value.isObject()) {
        return invalid(error,
                       fieldError(where, QStringLiteral("cada entrada deve ser um objecto")));
    }
    const QJsonObject entry = value.toObject();
    static const QStringList keys{
        QStringLiteral("id"),        QStringLiteral("desktopId"),        QStringLiteral("path"),
        QStringLiteral("arguments"), QStringLiteral("workingDirectory"), QStringLiteral("type"),
        QStringLiteral("sortOrder")};
    if (!exactKeys(entry, keys, where, error)) {
        return false;
    }
    for (const QString& key :
         {QStringLiteral("id"), QStringLiteral("desktopId"), QStringLiteral("path"),
          QStringLiteral("workingDirectory"), QStringLiteral("type")}) {
        if (!isString(entry, key, where, error)) {
            return false;
        }
    }
    if (!isTextArray(entry, QStringLiteral("arguments"), where, error) ||
        !isInteger(entry, QStringLiteral("sortOrder"), where, error)) {
        return false;
    }
    if (!safePath(entry.value(QStringLiteral("path")).toString()) ||
        !safePath(entry.value(QStringLiteral("workingDirectory")).toString())) {
        return invalid(error, fieldError(where, QStringLiteral("caminho contém '..'")));
    }
    for (const QJsonValue& argument : entry.value(QStringLiteral("arguments")).toArray()) {
        if (!safeArgument(argument.toString())) {
            return invalid(error, fieldError(where, QStringLiteral("argumento contém um "
                                                                   "caracter de shell")));
        }
    }
    return true;
}

bool validSelector(const QJsonValue& value, const QString& where, QString* error) {
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("'selector' deve ser um objecto")));
    }
    const QJsonObject selector = value.toObject();
    static const QStringList stringKeys{
        QStringLiteral("desktopFileName"), QStringLiteral("resourceClass"),
        QStringLiteral("resourceName"),    QStringLiteral("windowRole"),
        QStringLiteral("normalizedTitle"), QStringLiteral("titleKey"),
        QStringLiteral("outputName"),      QStringLiteral("outputSerial"),
        QStringLiteral("legacyWindowId"),  QStringLiteral("userRuleId")};
    static const QStringList boolKeys{QStringLiteral("normalWindow"), QStringLiteral("transient")};
    if (!knownKeysOnly(selector, stringKeys + boolKeys + QStringList{QStringLiteral("ordinal")},
                       where, error)) {
        return false;
    }
    for (const QString& key : stringKeys) {
        if (selector.contains(key) && !isString(selector, key, where, error)) {
            return false;
        }
    }
    for (const QString& key : boolKeys) {
        if (selector.contains(key) && !isBool(selector, key, where, error)) {
            return false;
        }
    }
    return !selector.contains(QStringLiteral("ordinal")) ||
           isInteger(selector, QStringLiteral("ordinal"), where, error);
}

bool validateLayout(const QJsonValue& value, bool allowSelector, QString* error) {
    if (value.isNull()) {
        return true;
    }
    const QString where = QStringLiteral("windowLayout");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("deve ser um objecto ou null")));
    }
    const QJsonObject layout = value.toObject();
    static const QStringList keys{QStringLiteral("id"), QStringLiteral("name"),
                                  QStringLiteral("windows")};
    if (!exactKeys(layout, keys, where, error) ||
        !isString(layout, QStringLiteral("id"), where, error) ||
        !isString(layout, QStringLiteral("name"), where, error) ||
        !isArray(layout, QStringLiteral("windows"), where, error)) {
        return false;
    }
    for (const QJsonValue& window : layout.value(QStringLiteral("windows")).toArray()) {
        if (!window.isObject()) {
            return invalid(error,
                           fieldError(where, QStringLiteral("cada janela deve ser um objecto")));
        }
        const QJsonObject rule = window.toObject();
        static const QStringList ruleKeys{QStringLiteral("windowId"), QStringLiteral("x"),
                                          QStringLiteral("y"), QStringLiteral("width"),
                                          QStringLiteral("height")};
        static const QStringList placementKeys{QStringLiteral("desktop"), QStringLiteral("screen")};
        // desktop/screen are optional so exports made before they existed stay importable.
        QStringList allowedKeys = ruleKeys + placementKeys;
        if (allowSelector) {
            allowedKeys.append(QStringLiteral("selector"));
        }
        if (!knownKeysOnly(rule, allowedKeys, where, error) ||
            !hasKeys(rule, ruleKeys, where, error) ||
            !isString(rule, QStringLiteral("windowId"), where, error)) {
            return false;
        }
        if (rule.contains(QStringLiteral("selector")) &&
            !validSelector(rule.value(QStringLiteral("selector")), where, error)) {
            return false;
        }
        for (const QString& key : {QStringLiteral("x"), QStringLiteral("y"),
                                   QStringLiteral("width"), QStringLiteral("height")}) {
            if (!isInteger(rule, key, where, error)) {
                return false;
            }
        }
        for (const QString& key : placementKeys) {
            if (rule.contains(key) &&
                (!isInteger(rule, key, where, error) || rule.value(key).toInt() < -1)) {
                return invalid(
                    error, fieldError(where, QStringLiteral("'%1' fora do intervalo").arg(key)));
            }
        }
    }
    return true;
}

bool safeAutomationTarget(const QString& target) {
    return !target.trimmed().isEmpty() && !target.contains(QStringLiteral("..")) &&
           !target.contains(u';') && !target.contains(u'|') && !target.contains(u'`') &&
           !target.contains(QStringLiteral("$(")) && !target.contains(u'\n');
}

bool validAutomationType(const QString& type) {
    static const QStringList types{QStringLiteral("delay"), QStringLiteral("launch"),
                                   QStringLiteral("openUrl"), QStringLiteral("setDesktop")};
    return types.contains(type);
}

bool validateAutomation(const QJsonValue& value, QString* error) {
    const QString where = QStringLiteral("automations");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada automatização deve ser um "
                                                               "objecto")));
    }
    const QJsonObject automation = value.toObject();
    static const QStringList keys{QStringLiteral("id"), QStringLiteral("name"),
                                  QStringLiteral("trigger"), QStringLiteral("enabled"),
                                  QStringLiteral("actions")};
    if (!exactKeys(automation, keys, where, error) ||
        !isArray(automation, QStringLiteral("actions"), where, error)) {
        return false;
    }
    for (const QString& key :
         {QStringLiteral("id"), QStringLiteral("name"), QStringLiteral("trigger")}) {
        if (!isString(automation, key, where, error)) {
            return false;
        }
    }
    if (!isBool(automation, QStringLiteral("enabled"), where, error)) {
        return false;
    }
    for (const QJsonValue& action : automation.value(QStringLiteral("actions")).toArray()) {
        const QJsonObject object = action.toObject();
        if (!action.isObject() ||
            !knownKeysOnly(object,
                           {QStringLiteral("id"), QStringLiteral("type"), QStringLiteral("target"),
                            QStringLiteral("delayMs")},
                           where, error) ||
            !hasKeys(object, {QStringLiteral("id"), QStringLiteral("type")}, where, error) ||
            !isString(object, QStringLiteral("id"), where, error) ||
            !isString(object, QStringLiteral("type"), where, error) ||
            !validAutomationType(object.value(QStringLiteral("type")).toString())) {
            return false;
        }
        // Esquema 1 aceita acções antigas sem target/delayMs; exportações novas escrevem ambos.
        const bool extended =
            object.contains(QStringLiteral("target")) || object.contains(QStringLiteral("delayMs"));
        if (extended && (!exactKeys(object,
                                    {QStringLiteral("id"), QStringLiteral("type"),
                                     QStringLiteral("target"), QStringLiteral("delayMs")},
                                    where, error) ||
                         !isString(object, QStringLiteral("target"), where, error) ||
                         !isInteger(object, QStringLiteral("delayMs"), where, error))) {
            return false;
        }
        if (extended) {
            const int delay = object.value(QStringLiteral("delayMs")).toInt();
            const QString target = object.value(QStringLiteral("target")).toString();
            const bool typeIsDelay =
                object.value(QStringLiteral("type")).toString() == QStringLiteral("delay");
            if (delay < 0 || delay > kMaxAutomationDelayMs ||
                (typeIsDelay ? !target.isEmpty() : !safeAutomationTarget(target))) {
                return invalid(error, fieldError(where, QStringLiteral("acção inválida")));
            }
        }
    }
    return true;
}

QJsonObject exportEntry(const LaunchEntry& entry) {
    QJsonObject object;
    object.insert(QStringLiteral("id"), entry.id);
    object.insert(QStringLiteral("desktopId"), entry.desktopId);
    object.insert(QStringLiteral("path"), entry.path);
    object.insert(QStringLiteral("arguments"), QJsonArray::fromStringList(entry.arguments));
    object.insert(QStringLiteral("workingDirectory"), entry.workingDirectory);
    object.insert(QStringLiteral("type"), entry.type);
    object.insert(QStringLiteral("sortOrder"), entry.sortOrder);
    return object;
}

QJsonObject selectorToJson(const WindowSelector& selector) {
    QJsonObject object;
    object.insert(QStringLiteral("desktopFileName"), selector.desktopFileName);
    object.insert(QStringLiteral("resourceClass"), selector.resourceClass);
    object.insert(QStringLiteral("resourceName"), selector.resourceName);
    object.insert(QStringLiteral("windowRole"), selector.windowRole);
    object.insert(QStringLiteral("normalizedTitle"), selector.normalizedTitle);
    object.insert(QStringLiteral("titleKey"), selector.titleKey);
    object.insert(QStringLiteral("outputName"), selector.outputName);
    object.insert(QStringLiteral("outputSerial"), selector.outputSerial);
    object.insert(QStringLiteral("legacyWindowId"), selector.legacyWindowId);
    object.insert(QStringLiteral("userRuleId"), selector.userRuleId);
    object.insert(QStringLiteral("normalWindow"), selector.normalWindow);
    object.insert(QStringLiteral("transient"), selector.transient);
    object.insert(QStringLiteral("ordinal"), selector.ordinal);
    return object;
}

WindowSelector selectorFromJson(const QJsonObject& object) {
    WindowSelector selector;
    selector.desktopFileName = object.value(QStringLiteral("desktopFileName")).toString();
    selector.resourceClass = object.value(QStringLiteral("resourceClass")).toString();
    selector.resourceName = object.value(QStringLiteral("resourceName")).toString();
    selector.windowRole = object.value(QStringLiteral("windowRole")).toString();
    selector.normalizedTitle = object.value(QStringLiteral("normalizedTitle")).toString();
    selector.titleKey = object.value(QStringLiteral("titleKey")).toString();
    selector.outputName = object.value(QStringLiteral("outputName")).toString();
    selector.outputSerial = object.value(QStringLiteral("outputSerial")).toString();
    selector.legacyWindowId = object.value(QStringLiteral("legacyWindowId")).toString();
    selector.userRuleId = object.value(QStringLiteral("userRuleId")).toString();
    selector.normalWindow = object.value(QStringLiteral("normalWindow")).toBool(true);
    selector.transient = object.value(QStringLiteral("transient")).toBool(false);
    selector.ordinal = object.value(QStringLiteral("ordinal")).toInt(-1);
    return selector;
}

QJsonObject exportLayout(const WindowLayout& layout) {
    QJsonArray windows;
    for (const WindowRule& rule : layout.windows) {
        QJsonObject object;
        object.insert(QStringLiteral("windowId"), rule.windowId);
        object.insert(QStringLiteral("selector"), selectorToJson(rule.selector));
        object.insert(QStringLiteral("x"), rule.x);
        object.insert(QStringLiteral("y"), rule.y);
        object.insert(QStringLiteral("width"), rule.width);
        object.insert(QStringLiteral("height"), rule.height);
        object.insert(QStringLiteral("desktop"), rule.desktop);
        object.insert(QStringLiteral("screen"), rule.screen);
        windows.append(object);
    }
    QJsonObject object;
    object.insert(QStringLiteral("id"), layout.id);
    object.insert(QStringLiteral("name"), layout.name);
    object.insert(QStringLiteral("windows"), windows);
    return object;
}

QJsonObject exportAutomation(const Automation& automation) {
    QJsonArray actions;
    for (const AutomationAction& action : automation.actions) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), action.id);
        object.insert(QStringLiteral("type"), action.type);
        object.insert(QStringLiteral("target"), action.target);
        object.insert(QStringLiteral("delayMs"), action.delayMs);
        actions.append(object);
    }
    QJsonObject object;
    object.insert(QStringLiteral("id"), automation.id);
    object.insert(QStringLiteral("name"), automation.name);
    object.insert(QStringLiteral("trigger"), automation.trigger);
    object.insert(QStringLiteral("enabled"), automation.enabled);
    object.insert(QStringLiteral("actions"), actions);
    return object;
}

LaunchEntry readEntry(const QJsonObject& object) {
    LaunchEntry entry;
    entry.id = object.value(QStringLiteral("id")).toString();
    entry.desktopId = object.value(QStringLiteral("desktopId")).toString();
    entry.path = object.value(QStringLiteral("path")).toString();
    entry.arguments = arrayToStringList(object.value(QStringLiteral("arguments")).toArray());
    entry.workingDirectory = object.value(QStringLiteral("workingDirectory")).toString();
    entry.type = object.value(QStringLiteral("type")).toString();
    entry.sortOrder = static_cast<int>(object.value(QStringLiteral("sortOrder")).toInteger());
    return entry;
}

WindowLayout readLayout(const QJsonObject& object) {
    WindowLayout layout;
    layout.id = object.value(QStringLiteral("id")).toString();
    layout.name = object.value(QStringLiteral("name")).toString();
    for (const QJsonValue& value : object.value(QStringLiteral("windows")).toArray()) {
        const QJsonObject window = value.toObject();
        WindowRule rule;
        rule.windowId = window.value(QStringLiteral("windowId")).toString();
        const QJsonValue selector = window.value(QStringLiteral("selector"));
        if (selector.isObject()) {
            rule.selector = selectorFromJson(selector.toObject());
        }
        if (rule.selector.legacyWindowId.isEmpty()) {
            rule.selector.legacyWindowId = rule.windowId;
        }
        rule.x = static_cast<int>(window.value(QStringLiteral("x")).toInteger());
        rule.y = static_cast<int>(window.value(QStringLiteral("y")).toInteger());
        rule.width = static_cast<int>(window.value(QStringLiteral("width")).toInteger());
        rule.height = static_cast<int>(window.value(QStringLiteral("height")).toInteger());
        rule.desktop = static_cast<int>(window.value(QStringLiteral("desktop")).toInteger(-1));
        rule.screen = static_cast<int>(window.value(QStringLiteral("screen")).toInteger(-1));
        layout.windows.append(rule);
    }
    return layout;
}

Automation readAutomation(const QJsonObject& object) {
    Automation automation;
    automation.id = object.value(QStringLiteral("id")).toString();
    automation.name = object.value(QStringLiteral("name")).toString();
    automation.trigger = object.value(QStringLiteral("trigger")).toString();
    automation.enabled = object.value(QStringLiteral("enabled")).toBool();
    for (const QJsonValue& value : object.value(QStringLiteral("actions")).toArray()) {
        const QJsonObject action = value.toObject();
        AutomationAction item;
        item.id = action.value(QStringLiteral("id")).toString();
        item.type = action.value(QStringLiteral("type")).toString();
        item.target = action.value(QStringLiteral("target")).toString();
        item.delayMs = static_cast<int>(action.value(QStringLiteral("delayMs")).toInteger());
        automation.actions.append(item);
    }
    return automation;
}

} // namespace

QJsonObject WorkspaceSerializer::exportWorkspace(const Workspace& workspace,
                                                 QList<LaunchEntry> launchEntries,
                                                 std::optional<WindowLayout> windowLayout,
                                                 QList<Automation> automations) {
    QJsonObject stored;
    stored.insert(QStringLiteral("id"), workspace.id);
    stored.insert(QStringLiteral("name"), workspace.name);
    stored.insert(QStringLiteral("description"), workspace.description);
    stored.insert(QStringLiteral("createdAt"), workspace.createdAt.toString(Qt::ISODateWithMs));
    stored.insert(QStringLiteral("updatedAt"), workspace.updatedAt.toString(Qt::ISODateWithMs));
    stored.insert(QStringLiteral("iconName"), workspace.iconName);
    stored.insert(QStringLiteral("accentColor"), workspace.accentColor);
    stored.insert(QStringLiteral("tags"), QJsonArray::fromStringList(workspace.tags));
    stored.insert(QStringLiteral("favorite"), workspace.favorite);
    stored.insert(QStringLiteral("archived"), workspace.archived);
    stored.insert(QStringLiteral("sortOrder"), workspace.sortOrder);

    QJsonArray entries;
    for (const LaunchEntry& entry : launchEntries) {
        entries.append(exportEntry(entry));
    }
    stored.insert(QStringLiteral("launchEntries"), entries);
    stored.insert(QStringLiteral("windowLayout"), windowLayout.has_value()
                                                      ? QJsonValue(exportLayout(*windowLayout))
                                                      : QJsonValue(QJsonValue::Null));

    QJsonArray automationValues;
    for (const Automation& automation : automations) {
        automationValues.append(exportAutomation(automation));
    }
    stored.insert(QStringLiteral("automations"), automationValues);

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(formatIdentifier));
    root.insert(QStringLiteral("schemaVersion"), 2);
    root.insert(QStringLiteral("workspace"), stored);
    return root;
}

bool WorkspaceSerializer::validate(const QByteArray& data, QString* error) {
    if (data.size() > maxImportBytes) {
        return invalid(error, QStringLiteral("O ficheiro é demasiado grande (máximo 1 MiB)."));
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return invalid(error, QStringLiteral("O ficheiro não contém JSON válido."));
    }
    const QJsonObject root = document.object();
    if (!exactKeys(root,
                   {QStringLiteral("format"), QStringLiteral("schemaVersion"),
                    QStringLiteral("workspace")},
                   QStringLiteral("raiz"), error)) {
        return false;
    }
    if (root.value(QStringLiteral("format")).toString() != QString::fromLatin1(formatIdentifier)) {
        return invalid(error, QStringLiteral("Formato de ficheiro desconhecido."));
    }
    const QJsonValue version = root.value(QStringLiteral("schemaVersion"));
    if (!isInteger(root, QStringLiteral("schemaVersion"), QStringLiteral("raiz"), error)) {
        return false;
    }
    const int schemaVersion = static_cast<int>(version.toInteger());
    if (schemaVersion != 1 && schemaVersion != 2) {
        return invalid(error,
                       QStringLiteral("Versão de esquema %1 não suportada. Esta aplicação suporta "
                                      "apenas as versões 1 e 2; atualize a aplicação ou reexporte "
                                      "o ficheiro com uma versão suportada.")
                           .arg(schemaVersion));
    }

    const QJsonValue workspaceValue = root.value(QStringLiteral("workspace"));
    if (!workspaceValue.isObject()) {
        return invalid(error, QStringLiteral("O campo 'workspace' deve ser um objecto."));
    }
    const QJsonObject workspace = workspaceValue.toObject();
    static const QStringList keys{QStringLiteral("id"),           QStringLiteral("name"),
                                  QStringLiteral("description"),  QStringLiteral("createdAt"),
                                  QStringLiteral("updatedAt"),    QStringLiteral("iconName"),
                                  QStringLiteral("accentColor"),  QStringLiteral("tags"),
                                  QStringLiteral("favorite"),     QStringLiteral("archived"),
                                  QStringLiteral("sortOrder"),    QStringLiteral("launchEntries"),
                                  QStringLiteral("windowLayout"), QStringLiteral("automations")};
    if (!exactKeys(workspace, keys, QStringLiteral("workspace"), error)) {
        return false;
    }
    for (const QString& key :
         {QStringLiteral("id"), QStringLiteral("name"), QStringLiteral("description"),
          QStringLiteral("iconName"), QStringLiteral("accentColor")}) {
        if (!isString(workspace, key, QStringLiteral("workspace"), error)) {
            return false;
        }
    }
    if (workspace.value(QStringLiteral("id")).toString().isEmpty() ||
        workspace.value(QStringLiteral("name")).toString().trimmed().isEmpty()) {
        return invalid(error, QStringLiteral("O contexto tem de ter identificador e nome."));
    }
    if (!WorkspaceSerializer::validIconName(
            workspace.value(QStringLiteral("iconName")).toString()) ||
        !WorkspaceSerializer::validAccentColor(
            workspace.value(QStringLiteral("accentColor")).toString())) {
        return invalid(error,
                       QStringLiteral("Ícone ou cor de destaque inválidos no contexto importado."));
    }
    if (!isValidTimestamp(workspace, QStringLiteral("createdAt"), QStringLiteral("workspace"),
                          error) ||
        !isValidTimestamp(workspace, QStringLiteral("updatedAt"), QStringLiteral("workspace"),
                          error) ||
        !isTextArray(workspace, QStringLiteral("tags"), QStringLiteral("workspace"), error) ||
        !isBool(workspace, QStringLiteral("favorite"), QStringLiteral("workspace"), error) ||
        !isBool(workspace, QStringLiteral("archived"), QStringLiteral("workspace"), error) ||
        !isInteger(workspace, QStringLiteral("sortOrder"), QStringLiteral("workspace"), error) ||
        !isArray(workspace, QStringLiteral("launchEntries"), QStringLiteral("workspace"), error) ||
        !validateLayout(workspace.value(QStringLiteral("windowLayout")), schemaVersion == 2,
                        error) ||
        !isArray(workspace, QStringLiteral("automations"), QStringLiteral("workspace"), error)) {
        return false;
    }
    for (const QJsonValue& value : workspace.value(QStringLiteral("launchEntries")).toArray()) {
        if (!validateEntry(value, error)) {
            return false;
        }
    }
    for (const QJsonValue& value : workspace.value(QStringLiteral("automations")).toArray()) {
        if (!validateAutomation(value, error)) {
            return false;
        }
    }
    return true;
}

std::optional<Workspace> WorkspaceSerializer::importWorkspace(const QByteArray& data,
                                                              WorkspaceRepository* repository,
                                                              QString* error) {
    if (repository == nullptr) {
        invalid(error, QStringLiteral("Não foi possível aceder à base de dados."));
        return std::nullopt;
    }
    if (!validate(data, error)) {
        return std::nullopt;
    }

    const QJsonObject workspace =
        QJsonDocument::fromJson(data).object().value(QStringLiteral("workspace")).toObject();

    Workspace result;
    result.id = workspace.value(QStringLiteral("id")).toString();
    result.name = workspace.value(QStringLiteral("name")).toString().trimmed();
    result.description = workspace.value(QStringLiteral("description")).toString();
    result.iconName = workspace.value(QStringLiteral("iconName")).toString();
    result.accentColor = workspace.value(QStringLiteral("accentColor")).toString();
    result.tags = arrayToStringList(workspace.value(QStringLiteral("tags")).toArray());
    result.favorite = workspace.value(QStringLiteral("favorite")).toBool();
    result.archived = workspace.value(QStringLiteral("archived")).toBool();
    result.sortOrder = static_cast<int>(workspace.value(QStringLiteral("sortOrder")).toInteger());
    result.createdAt =
        QDateTime::fromString(workspace.value(QStringLiteral("createdAt")).toString(),
                              Qt::ISODateWithMs)
            .toUTC();
    result.updatedAt =
        QDateTime::fromString(workspace.value(QStringLiteral("updatedAt")).toString(),
                              Qt::ISODateWithMs)
            .toUTC();

    QList<LaunchEntry> entries;
    for (const QJsonValue& value : workspace.value(QStringLiteral("launchEntries")).toArray()) {
        entries.append(readEntry(value.toObject()));
    }

    std::optional<WindowLayout> layout;
    const QJsonValue layoutValue = workspace.value(QStringLiteral("windowLayout"));
    if (!layoutValue.isNull()) {
        layout = readLayout(layoutValue.toObject());
    }

    QList<Automation> automations;
    for (const QJsonValue& value : workspace.value(QStringLiteral("automations")).toArray()) {
        automations.append(readAutomation(value.toObject()));
    }

    if (!repository->importWorkspaceData(result, entries, layout, automations, error)) {
        return std::nullopt;
    }
    return result;
}
