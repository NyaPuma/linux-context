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

    QSet<int> matchedInventory;
    bool topologyUsable = true;

    for (int i = 0; i < expected.size(); ++i) {
        const DisplaySnapshot& snapshot = expected.at(i);
        if (!hasUsableIdentity(snapshot)) {
            addIssue(
                result, CompatibilityReason::InvalidTopology,
                QStringLiteral("profile topology has a monitor without identity at position %1")
                    .arg(i));
            topologyUsable = false;
            continue;
        }
        if (!hasValidGeometry(snapshot)) {
            addIssue(
                result, CompatibilityReason::InvalidTopology,
                QStringLiteral("incomplete profile topology for %1").arg(displayLabel(snapshot)));
            topologyUsable = false;
            continue;
        }

        const bool hasSerial = !snapshot.serialNumber.isEmpty();
        if (hasSerial) {
            int profileSerialCount = 0;
            for (const DisplaySnapshot& other : expected) {
                if (other.serialNumber == snapshot.serialNumber) {
                    ++profileSerialCount;
                }
            }
            if (profileSerialCount > 1) {
                addIssue(
                    result, CompatibilityReason::DuplicateIdentity,
                    QStringLiteral("profile with duplicate serial: %1").arg(snapshot.serialNumber));
                topologyUsable = false;
                continue;
            }
        } else {
            int profileNameCount = 0;
            for (const DisplaySnapshot& other : expected) {
                if (other.serialNumber.isEmpty() && other.name == snapshot.name) {
                    ++profileNameCount;
                }
            }
            if (profileNameCount > 1) {
                addIssue(result, CompatibilityReason::DuplicateIdentity,
                         QStringLiteral("profile with duplicate name and no serial: %1")
                             .arg(snapshot.name));
                topologyUsable = false;
                continue;
            }
        }

        int matchIndex = -1;
        int matches = 0;
        if (hasSerial) {
            for (int j = 0; j < displays.size(); ++j) {
                if (displays.at(j).serialNumber == snapshot.serialNumber) {
                    ++matches;
                    matchIndex = j;
                }
            }
            if (matches == 0) {
                addIssue(
                    result, CompatibilityReason::MissingOutput,
                    QStringLiteral("output with serial %1 missing").arg(snapshot.serialNumber));
                continue;
            }
            if (matches > 1) {
                addIssue(result, CompatibilityReason::AmbiguousOutput,
                         QStringLiteral("serial %1 ambiguous in inventory (%2 outputs)")
                             .arg(snapshot.serialNumber)
                             .arg(matches));
                topologyUsable = false;
                continue;
            }
        } else {
            for (int j = 0; j < displays.size(); ++j) {
                if (displays.at(j).name == snapshot.name) {
                    ++matches;
                    matchIndex = j;
                }
            }
            if (matches == 0) {
                addIssue(result, CompatibilityReason::MissingOutput,
                         QStringLiteral("output %1 missing").arg(snapshot.name));
                continue;
            }
            if (matches > 1) {
                addIssue(result, CompatibilityReason::AmbiguousOutput,
                         QStringLiteral("name %1 ambiguous in inventory (%2 outputs)")
                             .arg(snapshot.name)
                             .arg(matches));
                topologyUsable = false;
                continue;
            }
        }

        if (matchedInventory.contains(matchIndex)) {
            addIssue(result, CompatibilityReason::DuplicateIdentity,
                     QStringLiteral("monitor %1 matches multiple profile monitors")
                         .arg(displayLabel(displays.at(matchIndex))));
            topologyUsable = false;
            continue;
        }
        matchedInventory.insert(matchIndex);

        const DisplayInfo& actual = displays.at(matchIndex);
        if (actual.width != snapshot.width || actual.height != snapshot.height) {
            addIssue(result, CompatibilityReason::ResolutionMismatch,
                     QStringLiteral("different resolution on %1: profile %2x%3, current %4x%5")
                         .arg(displayLabel(snapshot))
                         .arg(snapshot.width)
                         .arg(snapshot.height)
                         .arg(actual.width)
                         .arg(actual.height));
        }
        const int actualScalePercent = static_cast<int>(std::lround(actual.scale * 100.0));
        if (actualScalePercent != snapshot.scalePercent) {
            addIssue(result, CompatibilityReason::ScaleMismatch,
                     QStringLiteral("different scale on %1: profile %2%%, actual %3%%")
                         .arg(displayLabel(snapshot))
                         .arg(snapshot.scalePercent)
                         .arg(actualScalePercent));
        }
    }

    if (topologyUsable) {
        for (int j = 0; j < displays.size(); ++j) {
            if (!matchedInventory.contains(j)) {
                addIssue(result, CompatibilityReason::ExtraOutput,
                         QStringLiteral("extra output in inventory: %1")
                             .arg(displayLabel(displays.at(j))));
            }
        }
    }

    if (profile.rules.isEmpty()) {
        addIssue(result, CompatibilityReason::NoRules, QStringLiteral("profile has no rules"));
    }

    for (const WindowRule& rule : profile.rules) {
        const QString& ruleSerial = rule.selector.outputSerial;
        const QString& ruleName = rule.selector.outputName;
        const bool hasRuleOutput = !ruleSerial.isEmpty() || !ruleName.isEmpty();
        if (hasRuleOutput) {
            if (!ruleSerial.isEmpty() && inventorySerialCount(displays, ruleSerial) > 1) {
                addIssue(result, CompatibilityReason::AmbiguousOutput,
                         QStringLiteral("ambiguous monitor for rule %1: %2")
                             .arg(rule.windowId, ruleSerial));
            } else if (ruleSerial.isEmpty() && inventoryNameCount(displays, ruleName) > 1) {
                addIssue(result, CompatibilityReason::AmbiguousOutput,
                         QStringLiteral("ambiguous monitor for rule %1: %2")
                             .arg(rule.windowId, ruleName));
            } else if (!inventoryHasRuleOutput(displays, ruleSerial, ruleName)) {
                addIssue(result, CompatibilityReason::MissingRuleOutput,
                         QStringLiteral("missing monitor for rule %1: %2")
                             .arg(rule.windowId, ruleSerial.isEmpty() ? ruleName : ruleSerial));
            } else {
                const QString& ruleOutput = ruleSerial.isEmpty() ? ruleName : ruleSerial;
                bool inTopology = false;
                for (const DisplaySnapshot& snapshot : expected) {
                    if (!ruleSerial.isEmpty()) {
                        if (snapshot.serialNumber == ruleSerial) {
                            inTopology = true;
                            break;
                        }
                    } else if (snapshot.name == ruleName) {
                        inTopology = true;
                        break;
                    }
                }
                if (!inTopology) {
                    addIssue(
                        result, CompatibilityReason::RuleWithoutOutput,
                        QStringLiteral("rule %1 references output %2 outside the profile topology")
                            .arg(rule.windowId, ruleOutput));
                }
            }
        } else {
            addIssue(result, CompatibilityReason::RuleWithoutOutput,
                     QStringLiteral("rule %1 without identifiable output").arg(rule.windowId));
        }

        if (rule.desktop < -1 || rule.desktop >= desktopCount) {
            addIssue(result, CompatibilityReason::DesktopOutOfRange,
                     QStringLiteral("desktop %1 fora do intervalo (0..%2)")
                         .arg(rule.desktop)
                         .arg(qMax(0, desktopCount - 1)));
        }
        if (rule.selector.desktopFileName.isEmpty() && rule.selector.resourceClass.isEmpty()) {
            addIssue(result, CompatibilityReason::RulesWithoutApplication,
                     QStringLiteral("rule without application for %1").arg(rule.windowId));
        }
    }

    result.compatible = result.issues.isEmpty();
    return result;
}

} // namespace LayoutCompatibility
