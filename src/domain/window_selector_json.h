#pragma once

#include "domain/window_identity.h"

#include <QJsonObject>

// O formato de exportação e a base de dados local têm de ler/escrever exactamente
// os mesmos campos de um selector; manter uma única cópia evita divergências.
namespace WindowSelectorJson {

inline QJsonObject toJson(const WindowSelector& selector) {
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

inline WindowSelector fromJson(const QJsonObject& object) {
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

} // namespace WindowSelectorJson
