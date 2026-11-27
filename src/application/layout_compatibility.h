#pragma once

#include "domain/layout_profile.h"
#include "domain/ports/window_manager_backend.h"

#include <QList>
#include <QString>

enum class CompatibilityReason {
    Unknown,
    MissingOutput,
    ResolutionMismatch,
    DesktopOutOfRange,
    RulesWithoutApplication,
    MissingRuleOutput,
    NoRules,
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

// Pure: nada é movido e nenhum inventário é inferido. Identidade = serial -> nome -> índice
// legado; `desktopCount` é o valor corrente reportado pelo compositor.
[[nodiscard]] LayoutCompatibilityResult check(const LayoutProfile& profile,
                                              const QList<DisplayInfo>& displays, int desktopCount);

} // namespace LayoutCompatibility
