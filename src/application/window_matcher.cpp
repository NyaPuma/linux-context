#include "window_matcher.h"

#include <QHash>
#include <QSet>
#include <algorithm>

namespace WindowMatcher {
namespace {

struct Scoring final {
    MatchConfidence confidence = MatchConfidence::None;
    QString reason;
};

struct Candidate final {
    int windowIndex = -1;
    MatchConfidence confidence = MatchConfidence::None;
    QString reason;
};

[[nodiscard]] bool eligible(const WindowInfo& window) {
    return window.normalWindow && !window.transient;
}

// Empty persisted fields are never a signal: they must not match arbitrary live values.
[[nodiscard]] bool equalNonEmpty(const QString& persisted, const QString& live) {
    return !persisted.isEmpty() && persisted == live;
}

[[nodiscard]] Scoring score(const WindowSelector& selector, const WindowInfo& window,
                            int ordinalInGroup) {
    if (equalNonEmpty(selector.legacyWindowId, window.id)) {
        return {MatchConfidence::Exact, QStringLiteral("legacy-window-id")};
    }

    const QString liveTitle = normalizeTitle(window.title);
    const bool sameApp = equalNonEmpty(selector.desktopFileName, window.desktopFileName);

    if (sameApp && equalNonEmpty(selector.windowRole, window.windowRole) &&
        (equalNonEmpty(selector.resourceClass, window.resourceClass) ||
         equalNonEmpty(selector.resourceName, window.resourceName))) {
        return {MatchConfidence::High, QStringLiteral("identity-triple")};
    }

    if (sameApp && equalNonEmpty(selector.normalizedTitle, liveTitle)) {
        return {MatchConfidence::High, QStringLiteral("app-normalized-title")};
    }

    if (sameApp) {
        if (equalNonEmpty(selector.windowRole, window.windowRole) && selector.ordinal >= 0 &&
            selector.ordinal == ordinalInGroup) {
            return {MatchConfidence::Probable, QStringLiteral("role-ordinal")};
        }
        const QString selectorKey =
            selector.titleKey.isEmpty() ? titleKeyFor(selector.normalizedTitle) : selector.titleKey;
        if (equalNonEmpty(selectorKey, titleKeyFor(liveTitle)) &&
            liveTitle != selector.normalizedTitle) {
            return {MatchConfidence::Probable, QStringLiteral("title-key")};
        }
    }

    if (equalNonEmpty(selector.normalizedTitle, liveTitle)) {
        return {MatchConfidence::Weak, QStringLiteral("normalized-title")};
    }

    return {};
}

[[nodiscard]] MatchConfidence bestConfidence(const QList<Candidate>& candidates) {
    MatchConfidence best = MatchConfidence::None;
    for (const Candidate& candidate : candidates) {
        best = std::max(best, candidate.confidence);
    }
    return best;
}

} // namespace

QList<WindowMatch> match(const QList<WindowSelector>& selectors, const QList<WindowInfo>& windows) {
    // Ordinal is the position inside the per-app group of the live stacking order.
    QList<int> ordinals(windows.size(), -1);
    QHash<QString, int> nextOrdinal;
    for (int i = 0; i < windows.size(); ++i) {
        if (!eligible(windows.at(i))) {
            continue;
        }
        const QString app = windows.at(i).desktopFileName;
        const int ordinal = nextOrdinal.value(app, 0);
        ordinals.replace(i, ordinal);
        nextOrdinal.insert(app, ordinal + 1);
    }

    QList<WindowMatch> matches;
    matches.reserve(selectors.size());
    QSet<int> consumed;

    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        const WindowSelector& selector = selectors.at(ruleIndex);
        WindowMatch result;
        result.ruleIndex = ruleIndex;

        QList<Candidate> candidates;
        bool appPresent = false;
        for (int i = 0; i < windows.size(); ++i) {
            if (!eligible(windows.at(i))) {
                continue;
            }
            if (equalNonEmpty(selector.desktopFileName, windows.at(i).desktopFileName)) {
                appPresent = true;
            }
            if (consumed.contains(i)) {
                continue;
            }
            const Scoring scoring = score(selector, windows.at(i), ordinals.at(i));
            if (scoring.confidence != MatchConfidence::None) {
                candidates.append({i, scoring.confidence, scoring.reason});
            }
        }

        // An app-bound selector must not resolve via a title-only hit in another app.
        if (bestConfidence(candidates) != MatchConfidence::Exact &&
            !selector.desktopFileName.isEmpty() && !appPresent) {
            result.reason = QStringLiteral("missing-application");
            matches.append(result);
            continue;
        }

        if (candidates.isEmpty()) {
            result.reason = QStringLiteral("no-candidate");
            matches.append(result);
            continue;
        }

        const MatchConfidence best = bestConfidence(candidates);
        QList<Candidate> bestCandidates;
        for (const Candidate& candidate : candidates) {
            if (candidate.confidence == best) {
                bestCandidates.append(candidate);
            }
        }

        if (bestCandidates.size() != 1) {
            result.reason = QStringLiteral("ambiguous");
            matches.append(result);
            continue;
        }

        const Candidate& winner = bestCandidates.constFirst();
        result.windowIndex = winner.windowIndex;
        result.matchedWindowId = windows.at(winner.windowIndex).id;
        result.confidence = winner.confidence;
        result.reason = winner.reason;
        consumed.insert(winner.windowIndex);
        matches.append(result);
    }

    return matches;
}

} // namespace WindowMatcher
