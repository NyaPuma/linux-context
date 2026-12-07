#include "application/layout_compatibility.h"

#include <QSet>
#include <cmath>

namespace {

void addIssue(LayoutCompatibilityResult& result, CompatibilityReason reason,
              const QString& message) {
    for (const LayoutCompatibilityIssue& issue : result.issues) {
        if (issue.reason == reason && issue.message == message) {
            return;
        }
    }
    result.issues.append({reason, message});
}

[[nodiscard]] QString displayLabel(const QString& serial, const QString& name) {
    if (!serial.isEmpty() && !name.isEmpty()) {
        return QStringLiteral("%1 (serial %2)").arg(name, serial);
    }
    if (!serial.isEmpty()) {
        return QStringLiteral("serial %1").arg(serial);
    }
    if (!name.isEmpty()) {
        return name;
    }
    return QStringLiteral("<no identity>");
}

[[nodiscard]] QString displayLabel(const DisplaySnapshot& display) {
    return displayLabel(display.serialNumber, display.name);
}

[[nodiscard]] QString displayLabel(const DisplayInfo& display) {
    return displayLabel(display.serialNumber, display.name);
}

[[nodiscard]] bool hasUsableIdentity(const DisplaySnapshot& display) {
    return !display.serialNumber.isEmpty() || !display.name.isEmpty();
}

[[nodiscard]] bool hasValidGeometry(const DisplaySnapshot& display) {
    return display.width > 0 && display.height > 0 && display.scalePercent > 0;
}

[[nodiscard]] QList<DisplaySnapshot> profileDisplays(const LayoutProfile& profile,
                                                     LayoutCompatibilityResult& result) {
    if (!profile.displays.isEmpty()) {
        return profile.displays;
    }

    const DisplaySnapshot legacy = legacyDisplaySnapshot(profile);
    const bool hasIdentity = hasUsableIdentity(legacy);
    if (!hasIdentity) {
        addIssue(result, CompatibilityReason::Unknown,
                 QStringLiteral("profile without output identity"));
        return {};
    }
    if (!hasValidGeometry(legacy)) {
        addIssue(result, CompatibilityReason::InvalidTopology,
                 QStringLiteral("incomplete profile topology for %1").arg(displayLabel(legacy)));
        return {};
    }
    return {legacy};
}

[[nodiscard]] int inventorySerialCount(const QList<DisplayInfo>& displays, const QString& serial) {
    int count = 0;
    for (const DisplayInfo& display : displays) {
        if (display.serialNumber == serial) {
            ++count;
        }
    }
    return count;
}

[[nodiscard]] int inventoryNameCount(const QList<DisplayInfo>& displays, const QString& name) {
    int count = 0;
    for (const DisplayInfo& display : displays) {
        if (display.name == name) {
            ++count;
        }
    }
    return count;
}

[[nodiscard]] bool inventoryHasRuleOutput(const QList<DisplayInfo>& displays, const QString& serial,
                                          const QString& name) {
    for (const DisplayInfo& display : displays) {
        if (!serial.isEmpty() && display.serialNumber == serial) {
            return true;
        }
        if (serial.isEmpty() && !name.isEmpty() && display.name == name) {
            return true;
        }
    }
    return false;
}

} // namespace

bool LayoutCompatibilityResult::hasReason(CompatibilityReason reason) const {
    for (const LayoutCompatibilityIssue& issue : issues) {
        if (issue.reason == reason) {
            return true;
        }
    }
    return false;
}

namespace {

bool profileIdentityIsDuplicate(const DisplaySnapshot& snapshot,
                                const QList<DisplaySnapshot>& expected,
                                LayoutCompatibilityResult* result) {
    if (!snapshot.serialNumber.isEmpty()) {
        int profileSerialCount = 0;
        for (const DisplaySnapshot& other : expected) {
            if (other.serialNumber == snapshot.serialNumber) {
                ++profileSerialCount;
            }
        }
        if (profileSerialCount > 1) {
            addIssue(
                *result, CompatibilityReason::DuplicateIdentity,
                QStringLiteral("profile with duplicate serial: %1").arg(snapshot.serialNumber));
            return true;
        }
        return false;
    }
    int profileNameCount = 0;
    for (const DisplaySnapshot& other : expected) {
        if (other.serialNumber.isEmpty() && other.name == snapshot.name) {
            ++profileNameCount;
        }
    }
    if (profileNameCount > 1) {
        addIssue(
            *result, CompatibilityReason::DuplicateIdentity,
            QStringLiteral("profile with duplicate name and no serial: %1").arg(snapshot.name));
        return true;
    }
    return false;
}

int matchDisplayIndex(const DisplaySnapshot& snapshot, const QList<DisplayInfo>& displays,
                      LayoutCompatibilityResult* result, bool* topologyUsable) {
    const bool hasSerial = !snapshot.serialNumber.isEmpty();
    int matchIndex = -1;
    int matches = 0;
    for (int j = 0; j < displays.size(); ++j) {
        const bool same = hasSerial ? displays.at(j).serialNumber == snapshot.serialNumber
                                    : displays.at(j).name == snapshot.name;
        if (same) {
            ++matches;
            matchIndex = j;
        }
    }
    if (matches == 0) {
        addIssue(*result, CompatibilityReason::MissingOutput,
                 hasSerial
                     ? QStringLiteral("output with serial %1 missing").arg(snapshot.serialNumber)
                     : QStringLiteral("output %1 missing").arg(snapshot.name));
        return -1;
    }
    if (matches > 1) {
        addIssue(*result, CompatibilityReason::AmbiguousOutput,
                 hasSerial ? QStringLiteral("serial %1 ambiguous in inventory (%2 outputs)")
                                 .arg(snapshot.serialNumber)
                                 .arg(matches)
                           : QStringLiteral("name %1 ambiguous in inventory (%2 outputs)")
                                 .arg(snapshot.name)
                                 .arg(matches));
        *topologyUsable = false;
        return -1;
    }
    return matchIndex;
}

void checkDisplayGeometry(const DisplaySnapshot& snapshot, const DisplayInfo& actual,
                          LayoutCompatibilityResult* result) {
    if (actual.width != snapshot.width || actual.height != snapshot.height) {
        addIssue(*result, CompatibilityReason::ResolutionMismatch,
                 QStringLiteral("different resolution on %1: profile %2x%3, current %4x%5")
                     .arg(displayLabel(snapshot))
                     .arg(snapshot.width)
                     .arg(snapshot.height)
                     .arg(actual.width)
                     .arg(actual.height));
    }
    const int actualScalePercent = static_cast<int>(std::lround(actual.scale * 100.0));
    if (actualScalePercent != snapshot.scalePercent) {
        addIssue(*result, CompatibilityReason::ScaleMismatch,
                 QStringLiteral("different scale on %1: profile %2%%, actual %3%%")
                     .arg(displayLabel(snapshot))
                     .arg(snapshot.scalePercent)
                     .arg(actualScalePercent));
    }
}

void checkTopology(const QList<DisplaySnapshot>& expected, const QList<DisplayInfo>& displays,
                   LayoutCompatibilityResult* result) {
    QSet<int> matchedInventory;
    bool topologyUsable = true;

    for (int i = 0; i < expected.size(); ++i) {
        const DisplaySnapshot& snapshot = expected.at(i);
        if (!hasUsableIdentity(snapshot)) {
            addIssue(
                *result, CompatibilityReason::InvalidTopology,
                QStringLiteral("profile topology has a monitor without identity at position %1")
                    .arg(i));
            topologyUsable = false;
            continue;
        }
        if (!hasValidGeometry(snapshot)) {
            addIssue(
                *result, CompatibilityReason::InvalidTopology,
                QStringLiteral("incomplete profile topology for %1").arg(displayLabel(snapshot)));
            topologyUsable = false;
            continue;
        }
        if (profileIdentityIsDuplicate(snapshot, expected, result)) {
            topologyUsable = false;
            continue;
        }

        const int matchIndex = matchDisplayIndex(snapshot, displays, result, &topologyUsable);
        if (matchIndex < 0) {
            continue;
        }
        if (matchedInventory.contains(matchIndex)) {
            addIssue(*result, CompatibilityReason::DuplicateIdentity,
                     QStringLiteral("monitor %1 matches multiple profile monitors")
                         .arg(displayLabel(displays.at(matchIndex))));
            topologyUsable = false;
            continue;
        }
        matchedInventory.insert(matchIndex);
        checkDisplayGeometry(snapshot, displays.at(matchIndex), result);
    }

    if (topologyUsable) {
        for (int j = 0; j < displays.size(); ++j) {
            if (!matchedInventory.contains(j)) {
                addIssue(*result, CompatibilityReason::ExtraOutput,
                         QStringLiteral("extra output in inventory: %1")
                             .arg(displayLabel(displays.at(j))));
            }
        }
    }
}

bool ruleOutputInTopology(const WindowRule& rule, const QList<DisplaySnapshot>& expected) {
    for (const DisplaySnapshot& snapshot : expected) {
        if (!rule.selector.outputSerial.isEmpty()) {
            if (snapshot.serialNumber == rule.selector.outputSerial) {
                return true;
            }
        } else if (snapshot.name == rule.selector.outputName) {
            return true;
        }
    }
    return false;
}

void checkRuleOutput(const WindowRule& rule, const QList<DisplayInfo>& displays,
                     const QList<DisplaySnapshot>& expected, LayoutCompatibilityResult* result) {
    const QString& ruleSerial = rule.selector.outputSerial;
    const QString& ruleName = rule.selector.outputName;
    const bool hasRuleOutput = !ruleSerial.isEmpty() || !ruleName.isEmpty();
    if (!hasRuleOutput) {
        addIssue(*result, CompatibilityReason::RuleWithoutOutput,
                 QStringLiteral("rule %1 without identifiable output").arg(rule.windowId));
        return;
    }
    if (!ruleSerial.isEmpty() && inventorySerialCount(displays, ruleSerial) > 1) {
        addIssue(
            *result, CompatibilityReason::AmbiguousOutput,
            QStringLiteral("ambiguous monitor for rule %1: %2").arg(rule.windowId, ruleSerial));
        return;
    }
    if (ruleSerial.isEmpty() && inventoryNameCount(displays, ruleName) > 1) {
        addIssue(*result, CompatibilityReason::AmbiguousOutput,
                 QStringLiteral("ambiguous monitor for rule %1: %2").arg(rule.windowId, ruleName));
        return;
    }
    if (!inventoryHasRuleOutput(displays, ruleSerial, ruleName)) {
        addIssue(*result, CompatibilityReason::MissingRuleOutput,
                 QStringLiteral("missing monitor for rule %1: %2")
                     .arg(rule.windowId, ruleSerial.isEmpty() ? ruleName : ruleSerial));
        return;
    }
    if (!ruleOutputInTopology(rule, expected)) {
        const QString& ruleOutput = ruleSerial.isEmpty() ? ruleName : ruleSerial;
        addIssue(*result, CompatibilityReason::RuleWithoutOutput,
                 QStringLiteral("rule %1 references output %2 outside the profile topology")
                     .arg(rule.windowId, ruleOutput));
    }
}

void checkRules(const LayoutProfile& profile, const QList<DisplayInfo>& displays,
                const QList<DisplaySnapshot>& expected, int desktopCount,
                LayoutCompatibilityResult* result) {
    if (profile.rules.isEmpty()) {
        addIssue(*result, CompatibilityReason::NoRules, QStringLiteral("profile has no rules"));
    }
    for (const WindowRule& rule : profile.rules) {
        checkRuleOutput(rule, displays, expected, result);
        if (rule.desktop < -1 || rule.desktop >= desktopCount) {
            addIssue(*result, CompatibilityReason::DesktopOutOfRange,
                     QStringLiteral("desktop %1 is out of range (0..%2)")
                         .arg(rule.desktop)
                         .arg(qMax(0, desktopCount - 1)));
        }
        if (rule.selector.desktopFileName.isEmpty() && rule.selector.resourceClass.isEmpty()) {
            addIssue(*result, CompatibilityReason::RulesWithoutApplication,
                     QStringLiteral("rule without application for %1").arg(rule.windowId));
        }
    }
}

} // namespace

namespace LayoutCompatibility {

LayoutCompatibilityResult check(const LayoutProfile& profile, const QList<DisplayInfo>& displays,
                                int desktopCount) {
    LayoutCompatibilityResult result;

    if (displays.isEmpty()) {
        addIssue(result, CompatibilityReason::Unknown,
                 QStringLiteral("display inventory unavailable"));
        return result;
    }

    const QList<DisplaySnapshot> expected = profileDisplays(profile, result);
    if (expected.isEmpty()) {
        result.compatible = false;
        return result;
    }

    checkTopology(expected, displays, &result);
    checkRules(profile, displays, expected, desktopCount, &result);

    result.compatible = result.issues.isEmpty();
    return result;
}

} // namespace LayoutCompatibility
