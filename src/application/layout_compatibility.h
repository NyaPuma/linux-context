#pragma once

#include "domain/layout_profile.h"
#include "domain/ports/window_manager_backend.h"

#include <QList>
#include <QString>

enum class CompatibilityReason {
    Unknown,
    MissingOutput,
    ExtraOutput,
    AmbiguousOutput,
    DuplicateIdentity,
    ResolutionMismatch,
    ScaleMismatch,
    DesktopOutOfRange,
    RulesWithoutApplication,
    RuleWithoutOutput,
    MissingRuleOutput,
    NoRules,
    InvalidTopology,
};

struct LayoutCompatibilityIssue final {
    CompatibilityReason reason = CompatibilityReason::Unknown;
    QString message;
};

struct LayoutCompatibilityResult final {
    bool compatible = false;
    QList<LayoutCompatibilityIssue> issues;

    [[nodiscard]] bool hasReason(CompatibilityReason reason) const;
};

namespace LayoutCompatibility {

// Pure: compares the topology saved in profile.displays (or legacy scalar normalization)
// with the current inventory. Moves nothing, infers no inventory. Fails closed.
[[nodiscard]] LayoutCompatibilityResult check(const LayoutProfile& profile,
                                              const QList<DisplayInfo>& displays, int desktopCount);

} // namespace LayoutCompatibility
