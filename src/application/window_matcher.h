#pragma once

#include "domain/ports/window_manager_backend.h"
#include "domain/window_identity.h"

#include <QList>

namespace WindowMatcher {

// Pure, deterministic: one result per selector, in selector order.
[[nodiscard]] QList<WindowMatch> match(const QList<WindowSelector>& selectors,
                                       const QList<WindowInfo>& windows);

} // namespace WindowMatcher
