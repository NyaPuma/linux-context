#include "workspace_serializer.h"

#include "application/automation_path_guard.h"
#include "domain/automation_action.h"
#include "domain/automation_condition.h"
#include "domain/automation_variable.h"
#include "domain/layout_profile.h"
#include "domain/user_match_rule.h"
#include "domain/window_selector_json.h"
#include "infrastructure/workspace_repository.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>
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
constexpr qsizetype maxRuleTextLength = 256;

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

bool validateWindowRule(const QJsonValue& value, const QString& where, bool allowSelector,
                        QString* error) {
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada janela deve ser um objecto")));
    }
    const QJsonObject rule = value.toObject();
    static const QStringList ruleKeys{QStringLiteral("windowId"), QStringLiteral("x"),
                                      QStringLiteral("y"), QStringLiteral("width"),
                                      QStringLiteral("height")};
    static const QStringList placementKeys{QStringLiteral("desktop"), QStringLiteral("screen")};
    // desktop/screen are optional so exports made before they existed stay importable.
    QStringList allowedKeys = ruleKeys + placementKeys;
    if (allowSelector) {
        allowedKeys.append(QStringLiteral("selector"));
    }
    if (!knownKeysOnly(rule, allowedKeys, where, error) || !hasKeys(rule, ruleKeys, where, error) ||
        !isString(rule, QStringLiteral("windowId"), where, error)) {
        return false;
    }
    if (rule.contains(QStringLiteral("selector")) &&
        !validSelector(rule.value(QStringLiteral("selector")), where, error)) {
        return false;
    }
    for (const QString& key : {QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("width"),
                               QStringLiteral("height")}) {
        if (!isInteger(rule, key, where, error)) {
            return false;
        }
    }
    for (const QString& key : placementKeys) {
        if (rule.contains(key) &&
            (!isInteger(rule, key, where, error) || rule.value(key).toInt() < -1)) {
            return invalid(error,
                           fieldError(where, QStringLiteral("'%1' fora do intervalo").arg(key)));
        }
    }
    return true;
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
        if (!validateWindowRule(window, where, allowSelector, error)) {
            return false;
        }
    }
    return true;
}

bool safeRuleText(const QString& value); // Definida abaixo, usada também pelas novas secções.

// Caminhos guardados podem começar por ${nome}: substitui o placeholder por uma raiz permitida
// antes de exigir caminho absoluto, tal como o motor faz com o valor real da variável.
bool validStoredPath(const QString& value) {
    if (value.isEmpty() || value.size() > maxRuleTextLength || !safeRuleText(value)) {
        return false;
    }
    static const QRegularExpression placeholder(
        QStringLiteral(R"(\$\{([A-Za-z_][A-Za-z0-9_]*)\})"));
    QString resolved;
    qsizetype last = 0;
    QRegularExpressionMatchIterator matches = placeholder.globalMatch(value);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        resolved += value.mid(last, match.capturedStart() - last);
        resolved += QDir::homePath();
        last = match.capturedEnd();
    }
    resolved += value.mid(last);
    return !resolved.contains(QStringLiteral("${")) &&
           AutomationPathGuard::insideAllowedRoots(resolved);
}

bool validVariableName(const QString& name) {
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return name.size() <= maxRuleTextLength && pattern.match(name).hasMatch();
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

bool validateVariable(const QJsonValue& value, QString* error) {
    const QString where = QStringLiteral("variables");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada variável deve ser um "
                                                               "objecto")));
    }
    const QJsonObject variable = value.toObject();
    static const QStringList keys{QStringLiteral("id"), QStringLiteral("name"),
                                  QStringLiteral("kind"), QStringLiteral("value")};
    if (!exactKeys(variable, keys, where, error)) {
        return false;
    }
    for (const QString& key : keys) {
        if (!isString(variable, key, where, error)) {
            return false;
        }
    }
    const QString name = variable.value(QStringLiteral("name")).toString();
    const QString text = variable.value(QStringLiteral("value")).toString();
    const QString kind = variable.value(QStringLiteral("kind")).toString();
    if (variable.value(QStringLiteral("id")).toString().isEmpty() || !validVariableName(name) ||
        !safeRuleText(text) || !automationVariableKindFromName(kind).has_value()) {
        return invalid(error, fieldError(where, QStringLiteral("variável inválida")));
    }
    if (kind == QStringLiteral("Number")) {
        bool ok = false;
        const double number = text.toDouble(&ok);
        if (!ok || !std::isfinite(number)) {
            return invalid(error, fieldError(where, QStringLiteral("Number não é numérico")));
        }
    } else if (kind == QStringLiteral("Path") && !validStoredPath(text)) {
        return invalid(error, fieldError(where, QStringLiteral("Path fora das raízes permitidas")));
    }
    return true;
}

bool validateCondition(const QJsonValue& value, QSet<QString>* conditionIds, QString* error) {
    const QString where = QStringLiteral("conditions");
    if (!value.isObject()) {
        return invalid(error,
                       fieldError(where, QStringLiteral("cada condição deve ser um objecto")));
    }
    const QJsonObject condition = value.toObject();
    static const QStringList keys{QStringLiteral("id"), QStringLiteral("automationId"),
                                  QStringLiteral("variableName"), QStringLiteral("op"),
                                  QStringLiteral("value")};
    if (!exactKeys(condition, keys, where, error)) {
        return false;
    }
    for (const QString& key : keys) {
        if (!isString(condition, key, where, error)) {
            return false;
        }
    }
    const QString id = condition.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || condition.value(QStringLiteral("automationId")).toString().isEmpty() ||
        !validVariableName(condition.value(QStringLiteral("variableName")).toString()) ||
        !automationConditionOpFromName(condition.value(QStringLiteral("op")).toString())
             .has_value() ||
        !safeRuleText(condition.value(QStringLiteral("value")).toString())) {
        return invalid(error, fieldError(where, QStringLiteral("condição inválida")));
    }
    if (conditionIds != nullptr) {
        if (conditionIds->contains(id)) {
            return invalid(error, fieldError(where, QStringLiteral("id de condição repetido")));
        }
        conditionIds->insert(id);
    }
    return true;
}

bool validateTriggerConfig(const QJsonValue& value, const QSet<QString>& variableNames,
                           QString* error) {
    const QString where = QStringLiteral("triggerConfig");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("deve ser um objecto")));
    }
    const QJsonObject config = value.toObject();
    static const QStringList keys{QStringLiteral("path"), QStringLiteral("intervalMs"),
                                  QStringLiteral("consentGiven"), QStringLiteral("consentRevision"),
                                  QStringLiteral("consentRevisionAtGrant")};
    if (!exactKeys(config, keys, where, error) ||
        !isString(config, QStringLiteral("path"), where, error) ||
        !isInteger(config, QStringLiteral("intervalMs"), where, error) ||
        !isBool(config, QStringLiteral("consentGiven"), where, error) ||
        !isInteger(config, QStringLiteral("consentRevision"), where, error) ||
        !isInteger(config, QStringLiteral("consentRevisionAtGrant"), where, error)) {
        return false;
    }
    const QString path = config.value(QStringLiteral("path")).toString();
    const int interval = config.value(QStringLiteral("intervalMs")).toInt();
    const int revision = config.value(QStringLiteral("consentRevision")).toInt();
    const int revisionAtGrant = config.value(QStringLiteral("consentRevisionAtGrant")).toInt();
    if ((!path.isEmpty() && !validStoredPath(path)) ||
        (interval != 0 &&
         (interval < kMinAutomationIntervalMs || interval > kMaxAutomationIntervalMs)) ||
        revision < 0 || revisionAtGrant < -1) {
        return invalid(error, fieldError(where, QStringLiteral("configuração inválida")));
    }
    static const QRegularExpression placeholder(
        QStringLiteral(R"(\$\{([A-Za-z_][A-Za-z0-9_]*)\})"));
    QRegularExpressionMatchIterator matches = placeholder.globalMatch(path);
    while (matches.hasNext()) {
        const QString name = matches.next().captured(1);
        if (!variableNames.contains(name)) {
            return invalid(
                error, fieldError(where, QStringLiteral("o caminho do gatilho refere uma variável "
                                                        "inexistente: %1")
                                             .arg(name)));
        }
    }
    return true;
}

bool validatePermissions(const QJsonValue& value, QString* error) {
    const QString where = QStringLiteral("permissions");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("deve ser um objecto")));
    }
    const QJsonObject permissions = value.toObject();
    static const QStringList keys{QStringLiteral("grantedPermissions"),
                                  QStringLiteral("permissionsVersion")};
    if (!exactKeys(permissions, keys, where, error) ||
        !isTextArray(permissions, QStringLiteral("grantedPermissions"), where, error) ||
        !isInteger(permissions, QStringLiteral("permissionsVersion"), where, error)) {
        return false;
    }
    const int version = permissions.value(QStringLiteral("permissionsVersion")).toInt();
    if (version != 0 && version != 1) {
        return invalid(error, fieldError(where, QStringLiteral("versão de permissões inválida")));
    }
    QSet<QString> granted;
    for (const QJsonValue& item :
         permissions.value(QStringLiteral("grantedPermissions")).toArray()) {
        const QString name = item.toString();
        if (!automationPermissionFromName(name).has_value() || granted.contains(name)) {
            return invalid(error, fieldError(where, QStringLiteral("permissão inválida")));
        }
        granted.insert(name);
    }
    return true;
}

bool validateAutomation(const QJsonValue& value, int schemaVersion, QSet<QString>* conditionIds,
                        QString* error) {
    const QString where = QStringLiteral("automations");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada automatização deve ser um "
                                                               "objecto")));
    }
    const QJsonObject automation = value.toObject();
    static const QStringList keys{QStringLiteral("id"), QStringLiteral("name"),
                                  QStringLiteral("trigger"), QStringLiteral("enabled"),
                                  QStringLiteral("actions")};
    QStringList allowedKeys = keys;
    if (schemaVersion >= 4) {
        allowedKeys += {QStringLiteral("variables"), QStringLiteral("conditions"),
                        QStringLiteral("triggerConfig"), QStringLiteral("permissions")};
    }
    if (!exactKeys(automation, allowedKeys, where, error) ||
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
    QSet<QString> variableNames;
    QSet<QString> localConditionIds;
    if (schemaVersion >= 4) {
        if (!isArray(automation, QStringLiteral("variables"), where, error) ||
            !isArray(automation, QStringLiteral("conditions"), where, error) ||
            !validatePermissions(automation.value(QStringLiteral("permissions")), error)) {
            return false;
        }
        QSet<QString> variableIds;
        for (const QJsonValue& variable : automation.value(QStringLiteral("variables")).toArray()) {
            if (!validateVariable(variable, error)) {
                return false;
            }
            const QJsonObject object = variable.toObject();
            const QString id = object.value(QStringLiteral("id")).toString();
            const QString name = object.value(QStringLiteral("name")).toString();
            if (variableIds.contains(id) || variableNames.contains(name)) {
                return invalid(error, fieldError(where, QStringLiteral("variável repetida")));
            }
            variableIds.insert(id);
            variableNames.insert(name);
        }
        if (!validateTriggerConfig(automation.value(QStringLiteral("triggerConfig")), variableNames,
                                   error)) {
            return false;
        }
        for (const QJsonValue& condition :
             automation.value(QStringLiteral("conditions")).toArray()) {
            if (!validateCondition(condition, conditionIds, error)) {
                return false;
            }
            const QJsonObject object = condition.toObject();
            if (object.value(QStringLiteral("automationId")).toString() !=
                automation.value(QStringLiteral("id")).toString()) {
                return invalid(
                    error,
                    fieldError(where, QStringLiteral("a condição pertence a outra automatização")));
            }
            if (!variableNames.contains(object.value(QStringLiteral("variableName")).toString())) {
                return invalid(
                    error, fieldError(where, QStringLiteral(
                                                 "a condição refere uma variável inexistente")));
            }
            localConditionIds.insert(object.value(QStringLiteral("id")).toString());
        }
    }
    static const QStringList actionBaseKeys{QStringLiteral("id"), QStringLiteral("type"),
                                            QStringLiteral("target"), QStringLiteral("delayMs")};
    static const QStringList actionV4Keys{QStringLiteral("conditions"),
                                          QStringLiteral("requiredPermissions"),
                                          QStringLiteral("confirmBeforeRun")};
    QStringList actionKeys = actionBaseKeys;
    if (schemaVersion >= 4) {
        actionKeys += actionV4Keys;
    }
    for (const QJsonValue& action : automation.value(QStringLiteral("actions")).toArray()) {
        const QJsonObject object = action.toObject();
        if (!action.isObject() || !knownKeysOnly(object, actionKeys, where, error) ||
            !hasKeys(object, {QStringLiteral("id"), QStringLiteral("type")}, where, error) ||
            !isString(object, QStringLiteral("id"), where, error) ||
            !isString(object, QStringLiteral("type"), where, error) ||
            !validAutomationType(object.value(QStringLiteral("type")).toString())) {
            return false;
        }
        if (schemaVersion >= 4) {
            if (!exactKeys(object, actionKeys, where, error) ||
                !isString(object, QStringLiteral("target"), where, error) ||
                !isInteger(object, QStringLiteral("delayMs"), where, error) ||
                !isTextArray(object, QStringLiteral("conditions"), where, error) ||
                !isTextArray(object, QStringLiteral("requiredPermissions"), where, error) ||
                !isBool(object, QStringLiteral("confirmBeforeRun"), where, error)) {
                return false;
            }
            for (const QJsonValue& id : object.value(QStringLiteral("conditions")).toArray()) {
                if (id.toString().isEmpty() || !safeRuleText(id.toString())) {
                    return invalid(error,
                                   fieldError(where, QStringLiteral("id de condição inválido")));
                }
                if (!localConditionIds.contains(id.toString())) {
                    return invalid(
                        error, fieldError(where, QStringLiteral(
                                                     "a acção refere uma condição inexistente")));
                }
            }
            for (const QJsonValue& item :
                 object.value(QStringLiteral("requiredPermissions")).toArray()) {
                if (!automationPermissionFromName(item.toString()).has_value()) {
                    return invalid(error, fieldError(where, QStringLiteral("permissão inválida")));
                }
            }
        }
        // Esquema 1 aceita acções antigas sem target/delayMs; exportações novas escrevem ambos.
        const bool extended =
            object.contains(QStringLiteral("target")) || object.contains(QStringLiteral("delayMs"));
        if (schemaVersion < 4 && extended &&
            (!exactKeys(object, actionBaseKeys, where, error) ||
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

bool safeRuleText(const QString& value) {
    return value.size() <= maxRuleTextLength && !value.contains(u'\n') && !value.contains(u'\r') &&
           !value.contains(QStringLiteral("..")) && !value.contains(u';') &&
           !value.contains(u'|') && !value.contains(u'`') && !value.contains(QStringLiteral("$("));
}

bool validateDisplay(const QJsonValue& value, QString* error) {
    const QString where = QStringLiteral("profiles.displays");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada ecrã deve ser um objecto")));
    }
    const QJsonObject display = value.toObject();
    static const QStringList keys{
        QStringLiteral("name"),           QStringLiteral("serialNumber"),
        QStringLiteral("width"),          QStringLiteral("height"),
        QStringLiteral("scalePercent"),   QStringLiteral("logicalOriginX"),
        QStringLiteral("logicalOriginY"), QStringLiteral("hasLogicalOrigin")};
    if (!exactKeys(display, keys, where, error)) {
        return false;
    }
    for (const QString& key : {QStringLiteral("name"), QStringLiteral("serialNumber")}) {
        if (!isString(display, key, where, error) || !safeRuleText(display.value(key).toString())) {
            return invalid(error, fieldError(where, QStringLiteral("'%1' inválido").arg(key)));
        }
    }
    for (const QString& key : {QStringLiteral("width"), QStringLiteral("height")}) {
        if (!isInteger(display, key, where, error) || display.value(key).toInt() < 0) {
            return invalid(error, fieldError(where, QStringLiteral("'%1' inválido").arg(key)));
        }
    }
    if (!isInteger(display, QStringLiteral("scalePercent"), where, error) ||
        display.value(QStringLiteral("scalePercent")).toInt() < 1 ||
        display.value(QStringLiteral("scalePercent")).toInt() > 1000) {
        return invalid(error, fieldError(where, QStringLiteral("'scalePercent' inválido")));
    }
    for (const QString& key :
         {QStringLiteral("logicalOriginX"), QStringLiteral("logicalOriginY")}) {
        if (!isInteger(display, key, where, error)) {
            return false;
        }
    }
    return isBool(display, QStringLiteral("hasLogicalOrigin"), where, error);
}

bool validateProfile(const QJsonValue& value, int schemaVersion, QString* error) {
    const QString where = QStringLiteral("profiles");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada perfil deve ser um objecto")));
    }
    const QJsonObject profile = value.toObject();
    static const QStringList baseKeys{
        QStringLiteral("id"),        QStringLiteral("workspaceId"),  QStringLiteral("name"),
        QStringLiteral("outputKey"), QStringLiteral("outputSerial"), QStringLiteral("width"),
        QStringLiteral("height"),    QStringLiteral("scalePercent"), QStringLiteral("isDefault"),
        QStringLiteral("rules")};
    QStringList keys = baseKeys;
    if (schemaVersion >= 5) {
        keys.append(QStringLiteral("displays"));
    }
    if (!exactKeys(profile, keys, where, error)) {
        return false;
    }
    for (const QString& key :
         {QStringLiteral("id"), QStringLiteral("workspaceId"), QStringLiteral("name"),
          QStringLiteral("outputKey"), QStringLiteral("outputSerial")}) {
        if (!isString(profile, key, where, error) || !safeRuleText(profile.value(key).toString())) {
            return invalid(error, fieldError(where, QStringLiteral("'%1' inválido").arg(key)));
        }
    }
    if (profile.value(QStringLiteral("id")).toString().isEmpty() ||
        profile.value(QStringLiteral("workspaceId")).toString().isEmpty()) {
        return invalid(error, fieldError(where, QStringLiteral("falta o identificador")));
    }
    for (const QString& key : {QStringLiteral("width"), QStringLiteral("height")}) {
        if (!isInteger(profile, key, where, error) || profile.value(key).toInt() < 0) {
            return invalid(error, fieldError(where, QStringLiteral("'%1' inválido").arg(key)));
        }
    }
    if (!isInteger(profile, QStringLiteral("scalePercent"), where, error) ||
        profile.value(QStringLiteral("scalePercent")).toInt() < 1 ||
        profile.value(QStringLiteral("scalePercent")).toInt() > 1000) {
        return invalid(error, fieldError(where, QStringLiteral("'scalePercent' inválido")));
    }
    if (!isBool(profile, QStringLiteral("isDefault"), where, error) ||
        !isArray(profile, QStringLiteral("rules"), where, error)) {
        return false;
    }
    for (const QJsonValue& rule : profile.value(QStringLiteral("rules")).toArray()) {
        if (!validateWindowRule(rule, where, true, error)) {
            return false;
        }
    }
    if (schemaVersion >= 5) {
        if (!isArray(profile, QStringLiteral("displays"), where, error)) {
            return false;
        }
        const QJsonArray displays = profile.value(QStringLiteral("displays")).toArray();
        if (displays.isEmpty()) {
            return invalid(error,
                           fieldError(where, QStringLiteral("'displays' não pode estar vazio")));
        }
        for (const QJsonValue& display : displays) {
            if (!validateDisplay(display, error)) {
                return false;
            }
        }
    }
    return true;
}

bool validateUserRule(const QJsonValue& value, QString* error) {
    const QString where = QStringLiteral("matchRules");
    if (!value.isObject()) {
        return invalid(error, fieldError(where, QStringLiteral("cada regra deve ser um objecto")));
    }
    const QJsonObject rule = value.toObject();
    static const QStringList keys{QStringLiteral("id"),
                                  QStringLiteral("workspaceId"),
                                  QStringLiteral("desktopFileName"),
                                  QStringLiteral("resourceClass"),
                                  QStringLiteral("windowRole"),
                                  QStringLiteral("normalizedTitle"),
                                  QStringLiteral("outputName"),
                                  QStringLiteral("enabled")};
    if (!exactKeys(rule, keys, where, error)) {
        return false;
    }
    for (const QString& key : keys) {
        if (key == QStringLiteral("enabled")) {
            continue;
        }
        if (!isString(rule, key, where, error) || !safeRuleText(rule.value(key).toString())) {
            return invalid(error, fieldError(where, QStringLiteral("'%1' inválido").arg(key)));
        }
    }
    if (rule.value(QStringLiteral("id")).toString().isEmpty() ||
        rule.value(QStringLiteral("workspaceId")).toString().isEmpty()) {
        return invalid(error, fieldError(where, QStringLiteral("falta o identificador")));
    }
    return isBool(rule, QStringLiteral("enabled"), where, error);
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

QJsonObject exportWindow(const WindowRule& rule) {
    QJsonObject object;
    object.insert(QStringLiteral("windowId"), rule.windowId);
    object.insert(QStringLiteral("selector"), WindowSelectorJson::toJson(rule.selector));
    object.insert(QStringLiteral("x"), rule.x);
    object.insert(QStringLiteral("y"), rule.y);
    object.insert(QStringLiteral("width"), rule.width);
    object.insert(QStringLiteral("height"), rule.height);
    object.insert(QStringLiteral("desktop"), rule.desktop);
    object.insert(QStringLiteral("screen"), rule.screen);
    return object;
}

QJsonObject exportLayout(const WindowLayout& layout) {
    QJsonArray windows;
    for (const WindowRule& rule : layout.windows) {
        windows.append(exportWindow(rule));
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
        object.insert(QStringLiteral("conditions"), QJsonArray::fromStringList(action.conditions));
        object.insert(QStringLiteral("requiredPermissions"),
                      QJsonArray::fromStringList(action.requiredPermissions));
        object.insert(QStringLiteral("confirmBeforeRun"), action.confirmBeforeRun);
        actions.append(object);
    }
    QJsonArray variables;
    for (const AutomationVariable& variable : automation.variables) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), variable.id);
        object.insert(QStringLiteral("name"), variable.name);
        object.insert(QStringLiteral("kind"), automationVariableKindName(variable.kind));
        object.insert(QStringLiteral("value"), variable.value);
        variables.append(object);
    }
    QJsonArray conditions;
    for (const AutomationCondition& condition : automation.conditions) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), condition.id);
        object.insert(QStringLiteral("automationId"), condition.automationId);
        object.insert(QStringLiteral("variableName"), condition.variableName);
        object.insert(QStringLiteral("op"), automationConditionOpName(condition.op));
        object.insert(QStringLiteral("value"), condition.value);
        conditions.append(object);
    }
    QJsonObject triggerConfig;
    triggerConfig.insert(QStringLiteral("path"), automation.triggerPath);
    triggerConfig.insert(QStringLiteral("intervalMs"), automation.triggerIntervalMs);
    triggerConfig.insert(QStringLiteral("consentGiven"), automation.consentGiven);
    triggerConfig.insert(QStringLiteral("consentRevision"),
                         static_cast<qint64>(automation.consentRevision));
    triggerConfig.insert(QStringLiteral("consentRevisionAtGrant"),
                         automation.consentRevisionAtGrant);

    QJsonObject permissions;
    permissions.insert(QStringLiteral("grantedPermissions"),
                       QJsonArray::fromStringList(automation.grantedPermissions));
    permissions.insert(QStringLiteral("permissionsVersion"), automation.permissionsVersion);

    QJsonObject object;
    object.insert(QStringLiteral("id"), automation.id);
    object.insert(QStringLiteral("name"), automation.name);
    object.insert(QStringLiteral("trigger"), automation.trigger);
    object.insert(QStringLiteral("enabled"), automation.enabled);
    object.insert(QStringLiteral("actions"), actions);
    object.insert(QStringLiteral("variables"), variables);
    object.insert(QStringLiteral("conditions"), conditions);
    object.insert(QStringLiteral("triggerConfig"), triggerConfig);
    object.insert(QStringLiteral("permissions"), permissions);
    return object;
}

QJsonObject exportDisplay(const DisplaySnapshot& display) {
    QJsonObject object;
    object.insert(QStringLiteral("name"), display.name);
    object.insert(QStringLiteral("serialNumber"), display.serialNumber);
    object.insert(QStringLiteral("width"), display.width);
    object.insert(QStringLiteral("height"), display.height);
    object.insert(QStringLiteral("scalePercent"), display.scalePercent);
    object.insert(QStringLiteral("logicalOriginX"), display.logicalOriginX);
    object.insert(QStringLiteral("logicalOriginY"), display.logicalOriginY);
    object.insert(QStringLiteral("hasLogicalOrigin"), display.hasLogicalOrigin);
    return object;
}

QJsonObject exportProfile(const LayoutProfile& profile) {
    QJsonArray rules;
    for (const WindowRule& rule : profile.rules) {
        rules.append(exportWindow(rule));
    }
    QJsonArray displays;
    for (const DisplaySnapshot& display : profile.displays) {
        displays.append(exportDisplay(display));
    }
    QJsonObject object;
    object.insert(QStringLiteral("id"), profile.id);
    object.insert(QStringLiteral("workspaceId"), profile.workspaceId);
    object.insert(QStringLiteral("name"), profile.name);
    object.insert(QStringLiteral("outputKey"), profile.outputKey);
    object.insert(QStringLiteral("outputSerial"), profile.outputSerial);
    object.insert(QStringLiteral("width"), profile.width);
    object.insert(QStringLiteral("height"), profile.height);
    object.insert(QStringLiteral("scalePercent"), profile.scalePercent);
    object.insert(QStringLiteral("isDefault"), profile.isDefault);
    object.insert(QStringLiteral("rules"), rules);
    object.insert(QStringLiteral("displays"), displays);
    return object;
}

QJsonObject exportUserRule(const UserMatchRule& rule) {
    QJsonObject object;
    object.insert(QStringLiteral("id"), rule.id);
    object.insert(QStringLiteral("workspaceId"), rule.workspaceId);
    object.insert(QStringLiteral("desktopFileName"), rule.desktopFileName);
    object.insert(QStringLiteral("resourceClass"), rule.resourceClass);
    object.insert(QStringLiteral("windowRole"), rule.windowRole);
    object.insert(QStringLiteral("normalizedTitle"), rule.normalizedTitle);
    object.insert(QStringLiteral("outputName"), rule.outputName);
    object.insert(QStringLiteral("enabled"), rule.enabled);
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

WindowRule readWindow(const QJsonObject& window) {
    WindowRule rule;
    rule.windowId = window.value(QStringLiteral("windowId")).toString();
    const QJsonValue selector = window.value(QStringLiteral("selector"));
    if (selector.isObject()) {
        rule.selector = WindowSelectorJson::fromJson(selector.toObject());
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
    return rule;
}

WindowLayout readLayout(const QJsonObject& object) {
    WindowLayout layout;
    layout.id = object.value(QStringLiteral("id")).toString();
    layout.name = object.value(QStringLiteral("name")).toString();
    for (const QJsonValue& value : object.value(QStringLiteral("windows")).toArray()) {
        layout.windows.append(readWindow(value.toObject()));
    }
    return layout;
}

DisplaySnapshot readDisplay(const QJsonObject& object) {
    DisplaySnapshot display;
    display.name = object.value(QStringLiteral("name")).toString();
    display.serialNumber = object.value(QStringLiteral("serialNumber")).toString();
    display.width = static_cast<int>(object.value(QStringLiteral("width")).toInteger());
    display.height = static_cast<int>(object.value(QStringLiteral("height")).toInteger());
    display.scalePercent =
        static_cast<int>(object.value(QStringLiteral("scalePercent")).toInteger(100));
    display.logicalOriginX =
        static_cast<int>(object.value(QStringLiteral("logicalOriginX")).toInteger());
    display.logicalOriginY =
        static_cast<int>(object.value(QStringLiteral("logicalOriginY")).toInteger());
    display.hasLogicalOrigin = object.value(QStringLiteral("hasLogicalOrigin")).toBool();
    return display;
}

LayoutProfile readProfile(const QJsonObject& object) {
    LayoutProfile profile;
    profile.id = object.value(QStringLiteral("id")).toString();
    profile.workspaceId = object.value(QStringLiteral("workspaceId")).toString();
    profile.name = object.value(QStringLiteral("name")).toString();
    profile.outputKey = object.value(QStringLiteral("outputKey")).toString();
    profile.outputSerial = object.value(QStringLiteral("outputSerial")).toString();
    profile.width = static_cast<int>(object.value(QStringLiteral("width")).toInteger());
    profile.height = static_cast<int>(object.value(QStringLiteral("height")).toInteger());
    profile.scalePercent =
        static_cast<int>(object.value(QStringLiteral("scalePercent")).toInteger(100));
    profile.isDefault = object.value(QStringLiteral("isDefault")).toBool();
    for (const QJsonValue& value : object.value(QStringLiteral("rules")).toArray()) {
        profile.rules.append(readWindow(value.toObject()));
    }
    const QJsonValue displaysValue = object.value(QStringLiteral("displays"));
    if (displaysValue.isArray()) {
        for (const QJsonValue& value : displaysValue.toArray()) {
            profile.displays.append(readDisplay(value.toObject()));
        }
    } else {
        profile.displays.append(legacyDisplaySnapshot(profile));
    }
    return profile;
}

UserMatchRule readUserRule(const QJsonObject& object) {
    UserMatchRule rule;
    rule.id = object.value(QStringLiteral("id")).toString();
    rule.workspaceId = object.value(QStringLiteral("workspaceId")).toString();
    rule.desktopFileName = object.value(QStringLiteral("desktopFileName")).toString();
    rule.resourceClass = object.value(QStringLiteral("resourceClass")).toString();
    rule.windowRole = object.value(QStringLiteral("windowRole")).toString();
    rule.normalizedTitle = object.value(QStringLiteral("normalizedTitle")).toString();
    rule.outputName = object.value(QStringLiteral("outputName")).toString();
    rule.enabled = object.value(QStringLiteral("enabled")).toBool();
    return rule;
}

Automation readAutomation(const QJsonObject& object, int schemaVersion) {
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
        item.conditions = arrayToStringList(action.value(QStringLiteral("conditions")).toArray());
        item.requiredPermissions =
            arrayToStringList(action.value(QStringLiteral("requiredPermissions")).toArray());
        item.confirmBeforeRun = action.value(QStringLiteral("confirmBeforeRun")).toBool();
        automation.actions.append(item);
    }
    // Esquemas anteriores ao 4 não tinham variáveis, condições, permissões nem consentimento.
    if (schemaVersion < 4) {
        automation.permissionsVersion = 0;
        return automation;
    }
    for (const QJsonValue& value : object.value(QStringLiteral("variables")).toArray()) {
        const QJsonObject variable = value.toObject();
        AutomationVariable item;
        item.id = variable.value(QStringLiteral("id")).toString();
        item.name = variable.value(QStringLiteral("name")).toString();
        item.kind =
            automationVariableKindFromName(variable.value(QStringLiteral("kind")).toString())
                .value_or(AutomationVariableKind::Text);
        item.value = variable.value(QStringLiteral("value")).toString();
        automation.variables.append(item);
    }
    for (const QJsonValue& value : object.value(QStringLiteral("conditions")).toArray()) {
        const QJsonObject condition = value.toObject();
        AutomationCondition item;
        item.id = condition.value(QStringLiteral("id")).toString();
        item.automationId = condition.value(QStringLiteral("automationId")).toString();
        item.variableName = condition.value(QStringLiteral("variableName")).toString();
        item.op = automationConditionOpFromName(condition.value(QStringLiteral("op")).toString())
                      .value_or(AutomationConditionOp::Equals);
        item.value = condition.value(QStringLiteral("value")).toString();
        automation.conditions.append(item);
    }
    const QJsonObject triggerConfig = object.value(QStringLiteral("triggerConfig")).toObject();
    automation.triggerPath = triggerConfig.value(QStringLiteral("path")).toString();
    automation.triggerIntervalMs =
        static_cast<int>(triggerConfig.value(QStringLiteral("intervalMs")).toInteger());
    automation.consentGiven = triggerConfig.value(QStringLiteral("consentGiven")).toBool();
    automation.consentRevision =
        static_cast<quint64>(triggerConfig.value(QStringLiteral("consentRevision")).toInteger());
    automation.consentRevisionAtGrant = static_cast<qint64>(
        triggerConfig.value(QStringLiteral("consentRevisionAtGrant")).toInteger(-1));
    const QJsonObject permissions = object.value(QStringLiteral("permissions")).toObject();
    automation.grantedPermissions =
        arrayToStringList(permissions.value(QStringLiteral("grantedPermissions")).toArray());
    automation.permissionsVersion =
        static_cast<int>(permissions.value(QStringLiteral("permissionsVersion")).toInteger());
    return automation;
}

} // namespace

QJsonObject WorkspaceSerializer::exportWorkspace(const Workspace& workspace,
                                                 QList<LaunchEntry> launchEntries,
                                                 std::optional<WindowLayout> windowLayout,
                                                 QList<Automation> automations,
                                                 QList<LayoutProfile> profiles,
                                                 QList<UserMatchRule> userRules) {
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

    QJsonArray profileValues;
    for (const LayoutProfile& profile : profiles) {
        profileValues.append(exportProfile(profile));
    }
    stored.insert(QStringLiteral("profiles"), profileValues);

    QJsonArray userRuleValues;
    for (const UserMatchRule& rule : userRules) {
        userRuleValues.append(exportUserRule(rule));
    }
    stored.insert(QStringLiteral("matchRules"), userRuleValues);

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(formatIdentifier));
    root.insert(QStringLiteral("schemaVersion"), 5);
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
    if (schemaVersion < 1 || schemaVersion > 5) {
        return invalid(error,
                       QStringLiteral("Versão de esquema %1 não suportada. Esta aplicação suporta "
                                      "apenas as versões 1, 2, 3, 4 e 5; atualize a aplicação ou "
                                      "reexporte o ficheiro com uma versão suportada.")
                           .arg(schemaVersion));
    }

    const QJsonValue workspaceValue = root.value(QStringLiteral("workspace"));
    if (!workspaceValue.isObject()) {
        return invalid(error, QStringLiteral("O campo 'workspace' deve ser um objecto."));
    }
    const QJsonObject workspace = workspaceValue.toObject();
    QStringList keys{QStringLiteral("id"),           QStringLiteral("name"),
                     QStringLiteral("description"),  QStringLiteral("createdAt"),
                     QStringLiteral("updatedAt"),    QStringLiteral("iconName"),
                     QStringLiteral("accentColor"),  QStringLiteral("tags"),
                     QStringLiteral("favorite"),     QStringLiteral("archived"),
                     QStringLiteral("sortOrder"),    QStringLiteral("launchEntries"),
                     QStringLiteral("windowLayout"), QStringLiteral("automations")};
    if (schemaVersion >= 3) {
        keys.append(QStringLiteral("profiles"));
        keys.append(QStringLiteral("matchRules"));
    }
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
        !validateLayout(workspace.value(QStringLiteral("windowLayout")), schemaVersion >= 2,
                        error) ||
        !isArray(workspace, QStringLiteral("automations"), QStringLiteral("workspace"), error)) {
        return false;
    }
    for (const QJsonValue& value : workspace.value(QStringLiteral("launchEntries")).toArray()) {
        if (!validateEntry(value, error)) {
            return false;
        }
    }
    QSet<QString> conditionIds;
    for (const QJsonValue& value : workspace.value(QStringLiteral("automations")).toArray()) {
        if (!validateAutomation(value, schemaVersion, &conditionIds, error)) {
            return false;
        }
    }
    if (schemaVersion >= 3) {
        if (!isArray(workspace, QStringLiteral("profiles"), QStringLiteral("workspace"), error) ||
            !isArray(workspace, QStringLiteral("matchRules"), QStringLiteral("workspace"), error)) {
            return false;
        }
        for (const QJsonValue& value : workspace.value(QStringLiteral("profiles")).toArray()) {
            if (!validateProfile(value, schemaVersion, error)) {
                return false;
            }
        }
        for (const QJsonValue& value : workspace.value(QStringLiteral("matchRules")).toArray()) {
            if (!validateUserRule(value, error)) {
                return false;
            }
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

    const QJsonObject root = QJsonDocument::fromJson(data).object();
    const int schemaVersion =
        static_cast<int>(root.value(QStringLiteral("schemaVersion")).toInteger());
    const QJsonObject workspace = root.value(QStringLiteral("workspace")).toObject();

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
        automations.append(readAutomation(value.toObject(), schemaVersion));
    }

    QList<LayoutProfile> profiles;
    const QJsonValue profilesValue = workspace.value(QStringLiteral("profiles"));
    if (profilesValue.isArray()) {
        for (const QJsonValue& value : profilesValue.toArray()) {
            profiles.append(readProfile(value.toObject()));
        }
    }

    QList<UserMatchRule> userRules;
    const QJsonValue rulesValue = workspace.value(QStringLiteral("matchRules"));
    if (rulesValue.isArray()) {
        for (const QJsonValue& value : rulesValue.toArray()) {
            userRules.append(readUserRule(value.toObject()));
        }
    }

    if (!repository->importWorkspaceData(result, entries, layout, automations, profiles, userRules,
                                         error)) {
        return std::nullopt;
    }
    return result;
}
