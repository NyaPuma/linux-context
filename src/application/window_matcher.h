#pragma once

#include "domain/ports/window_manager_backend.h"
#include "domain/user_match_rule.h"
#include "domain/window_identity.h"

#include <QList>

namespace WindowMatcher {

// Pure, deterministic: one result per selector, in selector order.
// User rules only add explicit High edges to selectors carrying their id; the two-argument
// contract is unchanged.
[[nodiscard]] QList<WindowMatch> match(const QList<WindowSelector>& selectors,
                                       const QList<WindowInfo>& windows,
                                       const QList<UserMatchRule>& userRules = {});

} // namespace WindowMatcher
