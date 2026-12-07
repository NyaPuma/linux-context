#include "window_matcher.h"

#include <QByteArray>
#include <QHash>
#include <QList>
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

struct Edge final {
    int windowIndex = -1;
    MatchConfidence confidence = MatchConfidence::None;
    QString reason;
};

struct SolveResult final {
    bool valid = false;
    QList<int> profile; // Exact=2, High=1, no edge=0, in sorted selector order.
    QList<int> choice;  // window by sorted position, -1 when unassigned.
    // (sorted position, window) observed in all optimal assignments for this state.
    QSet<QPair<int, int>> possible;
};

// Deterministic guards: state and work limits in pruning. They do not guarantee
// coverage of any graph — they only limit time and memory. In case of
// exhaustion, nothing is promoted and strong edges remain "ambiguous".
constexpr int kSearchBudget = 100000;
constexpr int kWorkBudget = 1000000;

[[nodiscard]] bool eligible(const WindowInfo& window) {
    return window.normalWindow && !window.transient;
}

// Empty persisted fields are never a signal: they must not match arbitrary live values.
[[nodiscard]] bool equalNonEmpty(const QString& persisted, const QString& live) {
    return !persisted.isEmpty() && persisted == live;
}

// A rule needs an app identity plus at least one distinguishing criterion.
[[nodiscard]] bool hasUserRuleIdentity(const UserMatchRule& rule) {
    const bool hasApp = !rule.desktopFileName.isEmpty() || !rule.resourceClass.isEmpty();
    const bool hasDetail = !rule.windowRole.isEmpty() || !rule.normalizedTitle.isEmpty();
    return hasApp && hasDetail;
}

// Every non-empty criterion is exact; no wildcards, no partial matches.
[[nodiscard]] bool userRuleMatches(const UserMatchRule& rule, const WindowInfo& window) {
    if (!rule.desktopFileName.isEmpty() && rule.desktopFileName != window.desktopFileName) {
        return false;
    }
    if (!rule.resourceClass.isEmpty() && rule.resourceClass != window.resourceClass) {
        return false;
    }
    if (!rule.outputName.isEmpty() && rule.outputName != window.outputName) {
        return false;
    }
    if (!rule.windowRole.isEmpty() && rule.windowRole != window.windowRole) {
        return false;
    }
    if (!rule.normalizedTitle.isEmpty() && rule.normalizedTitle != normalizeTitle(window.title)) {
        return false;
    }
    return true;
}

[[nodiscard]] QString userRuleReason(const QString& id) {
    return id.isEmpty() ? QStringLiteral("user-rule") : QStringLiteral("user-rule:%1").arg(id);
}

[[nodiscard]] bool hasUsableDesktopFileName(const QString& desktopFileName) {
    return !desktopFileName.isEmpty();
}

[[nodiscard]] bool desktopFileNamesConflict(const WindowSelector& selector,
                                            const WindowInfo& window) {
    return hasUsableDesktopFileName(selector.desktopFileName) &&
           hasUsableDesktopFileName(window.desktopFileName) &&
           selector.desktopFileName != window.desktopFileName;
}

[[nodiscard]] bool sameAppIdentity(const WindowSelector& selector, const WindowInfo& window) {
    if (equalNonEmpty(selector.desktopFileName, window.desktopFileName)) {
        return true;
    }
    if (desktopFileNamesConflict(selector, window)) {
        return false;
    }
    return equalNonEmpty(selector.resourceClass, window.resourceClass);
}

[[nodiscard]] bool usesClassFallbackIdentity(const WindowSelector& selector,
                                             const WindowInfo& window) {
    return sameAppIdentity(selector, window) &&
           !equalNonEmpty(selector.desktopFileName, window.desktopFileName);
}

[[nodiscard]] Scoring score(const WindowSelector& selector, const WindowInfo& window,
                            int ordinalByDesktopFile, int ordinalByResourceClass) {
    if (equalNonEmpty(selector.legacyWindowId, window.id)) {
        return {MatchConfidence::Exact, QStringLiteral("legacy-window-id")};
    }

    const QString liveTitle = normalizeTitle(window.title);
    const bool sameApp = sameAppIdentity(selector, window);
    const int ordinalInGroup =
        usesClassFallbackIdentity(selector, window) ? ordinalByResourceClass : ordinalByDesktopFile;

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

[[nodiscard]] int confidenceRank(MatchConfidence confidence) {
    switch (confidence) {
    case MatchConfidence::Exact:
        return 2;
    case MatchConfidence::High:
        return 1;
    default:
        return 0;
    }
}

[[nodiscard]] bool isStrong(MatchConfidence confidence) {
    return confidence == MatchConfidence::Exact || confidence == MatchConfidence::High;
}

[[nodiscard]] int compareProfiles(const QList<int>& left, const QList<int>& right) {
    for (qsizetype i = 0; i < left.size() && i < right.size(); ++i) {
        if (left.at(i) != right.at(i)) {
            return left.at(i) < right.at(i) ? -1 : 1;
        }
    }
    return left.size() == right.size() ? 0 : (left.size() < right.size() ? -1 : 1);
}

// Pruning: maximum cardinality reachable from this position with free windows.
[[nodiscard]] int matchingBound(int pos, const QList<int>& used, int windowCount,
                                const QList<QList<Edge>>& edgesByPosition, int& workUsed) {
    QList<int> owner(windowCount, -1);
    bool exceeded = false;
    const auto augment = [&](const auto& self, int rulePos, QSet<int>& seen) -> bool {
        for (const Edge& edge : edgesByPosition.at(rulePos)) {
            if (++workUsed > kWorkBudget) {
                exceeded = true;
                return false;
            }
            if (used.contains(edge.windowIndex) || seen.contains(edge.windowIndex)) {
                continue;
            }
            seen.insert(edge.windowIndex);
            if (owner.at(edge.windowIndex) == -1 || self(self, owner.at(edge.windowIndex), seen)) {
                owner.replace(edge.windowIndex, rulePos);
                return true;
            }
        }
        return false;
    };

    int count = 0;
    for (int rulePos = pos; rulePos < edgesByPosition.size(); ++rulePos) {
        QSet<int> seen;
        if (augment(augment, rulePos, seen)) {
            ++count;
        }
        if (exceeded) {
            return -1;
        }
    }
    return count;
}

[[nodiscard]] QByteArray stateKey(int pos, const QList<int>& used) {
    QByteArray key = QByteArray::number(pos);
    for (int windowIndex : used) {
        key.append(':');
        key.append(QByteArray::number(windowIndex));
    }
    return key;
}

} // namespace

struct RuleContext final {
    QList<QList<Candidate>> candidatesByRule;
    QList<bool> appPresentByRule;
};

[[nodiscard]] QHash<QString, const UserMatchRule*>
enabledUserRules(const QList<UserMatchRule>& userRules) {
    QHash<QString, const UserMatchRule*> rulesById;
    for (const UserMatchRule& rule : userRules) {
        if (rule.enabled && hasUserRuleIdentity(rule)) {
            rulesById.insert(rule.id, &rule);
        }
    }
    return rulesById;
}

void computeOrdinals(const QList<WindowInfo>& windows, QList<int>* byDesktopFile,
                     QList<int>* byResourceClass) {
    byDesktopFile->fill(-1, windows.size());
    byResourceClass->fill(-1, windows.size());
    QHash<QString, int> nextDesktopOrdinal;
    QHash<QString, int> nextResourceOrdinal;
    for (int i = 0; i < windows.size(); ++i) {
        if (!eligible(windows.at(i))) {
            continue;
        }
        const WindowInfo& window = windows.at(i);
        if (hasUsableDesktopFileName(window.desktopFileName)) {
            const int ordinal = nextDesktopOrdinal.value(window.desktopFileName, 0);
            byDesktopFile->replace(i, ordinal);
            nextDesktopOrdinal.insert(window.desktopFileName, ordinal + 1);
        }
        if (!window.resourceClass.isEmpty()) {
            const int ordinal = nextResourceOrdinal.value(window.resourceClass, 0);
            byResourceClass->replace(i, ordinal);
            nextResourceOrdinal.insert(window.resourceClass, ordinal + 1);
        }
    }
}

[[nodiscard]] int findUserRuleWindow(const WindowSelector& selector, const UserMatchRule* userRule,
                                     const QList<WindowInfo>& windows) {
    if (userRule == nullptr) {
        return -1;
    }
    int ruleWindow = -1;
    for (int i = 0; i < windows.size(); ++i) {
        if (!eligible(windows.at(i)) || !userRuleMatches(*userRule, windows.at(i))) {
            continue;
        }
        if (!sameAppIdentity(selector, windows.at(i))) {
            continue;
        }
        if (ruleWindow >= 0) {
            return -1; // several candidates: the rule produces no edge
        }
        ruleWindow = i;
    }
    return ruleWindow;
}

void appendUserRuleCandidate(const WindowSelector& selector, int ruleWindow, int windowIndex,
                             const Scoring& scoring, QList<Candidate>* candidates) {
    if (ruleWindow != windowIndex) {
        return;
    }
    const QString reason = userRuleReason(selector.userRuleId);
    if (scoring.confidence == MatchConfidence::Exact) {
        return; // legacy identity keeps its Exact rank and reason
    }
    if (scoring.confidence == MatchConfidence::High) {
        candidates->last().reason = reason;
        return;
    }
    candidates->append({windowIndex, MatchConfidence::High, reason});
}

[[nodiscard]] RuleContext collectRuleCandidates(const QList<WindowSelector>& selectors,
                                                const QList<WindowInfo>& windows,
                                                const QList<UserMatchRule>& userRules) {
    const QHash<QString, const UserMatchRule*> rulesById = enabledUserRules(userRules);
    QList<int> ordinalsByDesktopFile;
    QList<int> ordinalsByResourceClass;
    computeOrdinals(windows, &ordinalsByDesktopFile, &ordinalsByResourceClass);

    RuleContext context;
    context.candidatesByRule.reserve(selectors.size());
    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        const WindowSelector& selector = selectors.at(ruleIndex);
        const UserMatchRule* userRule =
            selector.userRuleId.isEmpty() ? nullptr : rulesById.value(selector.userRuleId, nullptr);
        const int ruleWindow = findUserRuleWindow(selector, userRule, windows);

        QList<Candidate> candidates;
        bool appPresent = false;
        for (int i = 0; i < windows.size(); ++i) {
            if (!eligible(windows.at(i))) {
                continue;
            }
            if (sameAppIdentity(selector, windows.at(i))) {
                appPresent = true;
            }
            const Scoring scoring = score(selector, windows.at(i), ordinalsByDesktopFile.at(i),
                                          ordinalsByResourceClass.at(i));
            if (scoring.confidence != MatchConfidence::None) {
                candidates.append({i, scoring.confidence, scoring.reason});
            }
            appendUserRuleCandidate(selector, ruleWindow, i, scoring, &candidates);
        }
        context.candidatesByRule.append(candidates);
        context.appPresentByRule.append(appPresent);
    }
    return context;
}

struct OrderedEdges final {
    QList<int> order;
    QList<QList<Edge>> byPosition;
};

[[nodiscard]] OrderedEdges buildOrderedEdges(const QList<QList<Candidate>>& candidatesByRule) {
    QList<QList<Edge>> edgesByRule;
    edgesByRule.reserve(candidatesByRule.size());
    for (const QList<Candidate>& candidates : candidatesByRule) {
        QList<Edge> edges;
        for (const Candidate& candidate : candidates) {
            if (isStrong(candidate.confidence)) {
                edges.append({candidate.windowIndex, candidate.confidence, candidate.reason});
            }
        }
        edgesByRule.append(edges);
    }

    QList<int> order;
    for (int ruleIndex = 0; ruleIndex < candidatesByRule.size(); ++ruleIndex) {
        order.append(ruleIndex);
    }
    std::stable_sort(order.begin(), order.end(), [&edgesByRule](int left, int right) {
        if (edgesByRule.at(left).size() != edgesByRule.at(right).size()) {
            return edgesByRule.at(left).size() < edgesByRule.at(right).size();
        }
        return left < right;
    });
    OrderedEdges result;
    result.order = order;
    for (int ruleIndex : order) {
        result.byPosition.append(edgesByRule.at(ruleIndex));
    }
    return result;
}

[[nodiscard]] int computeTargetMatches(const OrderedEdges& edges, int windowCount) {
    QList<int> owner(windowCount, -1);
    const auto assign = [&](const auto& self, int rulePos, QSet<int>& seen) -> bool {
        for (const Edge& edge : edges.byPosition.at(rulePos)) {
            if (seen.contains(edge.windowIndex)) {
                continue;
            }
            seen.insert(edge.windowIndex);
            if (owner.at(edge.windowIndex) == -1 || self(self, owner.at(edge.windowIndex), seen)) {
                owner.replace(edge.windowIndex, rulePos);
                return true;
            }
        }
        return false;
    };
    int targetMatches = 0;
    for (int rulePos = 0; rulePos < edges.order.size(); ++rulePos) {
        QSet<int> seen;
        if (assign(assign, rulePos, seen)) {
            ++targetMatches;
        }
    }
    return targetMatches;
}

struct SolveContext final {
    const QList<QList<Edge>>* edgesByPosition = nullptr;
    int windowCount = 0;
    int targetMatches = 0;
    int budgetUsed = 0;
    int workUsed = 0;
    bool budgetExceeded = false;
    QHash<QByteArray, SolveResult> memo;
};

[[nodiscard]] SolveResult solveAssignments(SolveContext* context, int pos, const QList<int>& used) {
    if (context->budgetExceeded) {
        return {};
    }
    if (pos >= context->edgesByPosition->size()) {
        SolveResult done;
        done.valid = used.size() == context->targetMatches;
        return done;
    }
    const QByteArray key = stateKey(pos, used);
    if (context->memo.contains(key)) {
        return context->memo.value(key);
    }
    if (++context->budgetUsed > kSearchBudget) {
        context->budgetExceeded = true;
        return {};
    }

    const int required = context->targetMatches - static_cast<int>(used.size());
    const int maximum = matchingBound(pos, used, context->windowCount, *context->edgesByPosition,
                                      context->workUsed);
    if (maximum < 0) {
        context->budgetExceeded = true;
        return {};
    }
    SolveResult best;
    if (required < 0 || maximum < required) {
        return {};
    }

    QList<QPair<int, int>> options{{0, -1}};
    if (required > 0) {
        for (const Edge& edge : context->edgesByPosition->at(pos)) {
            if (!used.contains(edge.windowIndex)) {
                options.append({confidenceRank(edge.confidence), edge.windowIndex});
            }
        }
    }
    std::stable_sort(options.begin(), options.end(),
                     [](const QPair<int, int>& left, const QPair<int, int>& right) {
                         if (left.first != right.first) {
                             return left.first > right.first;
                         }
                         return left.second < right.second;
                     });
    for (const QPair<int, int>& option : options) {
        const int rank = option.first;
        const int windowIndex = option.second;
        // A lower rank at this position can never match the best profile found.
        if (best.valid && rank < best.profile.constFirst()) {
            break;
        }
        QList<int> nextUsed = used;
        if (windowIndex >= 0) {
            const auto at = std::lower_bound(nextUsed.begin(), nextUsed.end(), windowIndex);
            nextUsed.insert(at, windowIndex);
        }
        const SolveResult child = solveAssignments(context, pos + 1, nextUsed);
        if (!child.valid) {
            if (context->budgetExceeded) {
                break;
            }
            continue;
        }
        QList<int> profile{rank};
        profile.append(child.profile);
        const int comparison = best.valid ? compareProfiles(profile, best.profile) : 1;
        if (comparison > 0) {
            QList<int> choice{windowIndex};
            choice.append(child.choice);
            best = {true, profile, choice, child.possible};
            best.possible.insert(qMakePair(pos, windowIndex));
        } else if (comparison == 0) {
            best.possible.unite(child.possible);
            best.possible.insert(qMakePair(pos, windowIndex));
        }
        if (context->budgetExceeded) {
            break;
        }
    }
    context->memo.insert(key, best);
    return best;
}

[[nodiscard]] QSet<int> differingPositions(const SolveResult& solution) {
    QHash<int, QSet<int>> observedValues;
    for (const auto& value : solution.possible) {
        auto it = observedValues.find(value.first);
        if (it == observedValues.end()) {
            observedValues.insert(value.first, {value.second});
        } else {
            it->insert(value.second);
        }
    }
    QSet<int> differing;
    for (auto it = observedValues.constBegin(); it != observedValues.constEnd(); ++it) {
        if (it.value().size() > 1) {
            differing.insert(it.key());
        }
    }
    return differing;
}

[[nodiscard]] QList<WindowMatch> initialMatches(int count) {
    QList<WindowMatch> matches;
    matches.reserve(count);
    for (int ruleIndex = 0; ruleIndex < count; ++ruleIndex) {
        WindowMatch result;
        result.ruleIndex = ruleIndex;
        matches.append(result);
    }
    return matches;
}

void applySolvedMatches(const OrderedEdges& edges, const SolveResult& solution,
                        const QList<WindowInfo>& windows, bool budgetExceeded,
                        QList<WindowMatch>* matches, QSet<int>* consumed) {
    if (budgetExceeded || !solution.valid) {
        for (int pos = 0; pos < edges.order.size(); ++pos) {
            if (!edges.byPosition.at(pos).isEmpty()) {
                WindowMatch updated = matches->at(edges.order.at(pos));
                updated.reason = QStringLiteral("ambiguous");
                matches->replace(edges.order.at(pos), updated);
            }
        }
        return;
    }

    const QSet<int> differing = differingPositions(solution);
    for (int pos = 0; pos < edges.order.size(); ++pos) {
        if (differing.contains(pos)) {
            WindowMatch updated = matches->at(edges.order.at(pos));
            updated.reason = QStringLiteral("ambiguous");
            matches->replace(edges.order.at(pos), updated);
            continue;
        }
        const int windowIndex = solution.choice.value(pos, -1);
        if (windowIndex < 0) {
            continue;
        }
        for (const Edge& edge : edges.byPosition.at(pos)) {
            if (edge.windowIndex != windowIndex) {
                continue;
            }
            WindowMatch updated = matches->at(edges.order.at(pos));
            updated.windowIndex = edge.windowIndex;
            updated.matchedWindowId = windows.at(edge.windowIndex).id;
            updated.confidence = edge.confidence;
            updated.reason = edge.reason;
            matches->replace(edges.order.at(pos), updated);
            consumed->insert(edge.windowIndex);
            break;
        }
    }
}

[[nodiscard]] bool hasAnyAppIdentity(const WindowSelector& selector) {
    return hasUsableDesktopFileName(selector.desktopFileName) || !selector.resourceClass.isEmpty();
}

void finalizeWeakMatches(const QList<WindowSelector>& selectors, const QList<WindowInfo>& windows,
                         const RuleContext& context, QList<WindowMatch>* matches,
                         QSet<int>* consumed) {
    // Weak/Probable remain unresolved for movement, with the same reasons as before.
    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        WindowMatch result = matches->at(ruleIndex);
        if (!result.reason.isEmpty()) {
            continue;
        }
        QList<Candidate> weakCandidates;
        for (const Candidate& candidate : context.candidatesByRule.at(ruleIndex)) {
            if (!consumed->contains(candidate.windowIndex) && !isStrong(candidate.confidence)) {
                weakCandidates.append(candidate);
            }
        }
        const WindowSelector& selector = selectors.at(ruleIndex);
        if (!context.appPresentByRule.at(ruleIndex) && hasAnyAppIdentity(selector)) {
            result.reason = QStringLiteral("missing-application");
            matches->replace(ruleIndex, result);
            continue;
        }
        if (weakCandidates.isEmpty()) {
            result.reason = QStringLiteral("no-candidate");
            matches->replace(ruleIndex, result);
            continue;
        }
        MatchConfidence best = MatchConfidence::None;
        for (const Candidate& candidate : weakCandidates) {
            best = std::max(best, candidate.confidence);
        }
        QList<Candidate> bestCandidates;
        for (const Candidate& candidate : weakCandidates) {
            if (candidate.confidence == best) {
                bestCandidates.append(candidate);
            }
        }
        if (bestCandidates.size() != 1) {
            result.reason = QStringLiteral("ambiguous");
            matches->replace(ruleIndex, result);
            continue;
        }
        const Candidate& winner = bestCandidates.constFirst();
        result.windowIndex = winner.windowIndex;
        result.matchedWindowId = windows.at(winner.windowIndex).id;
        result.confidence = winner.confidence;
        result.reason = winner.reason;
        matches->replace(ruleIndex, result);
        consumed->insert(winner.windowIndex);
    }
}

QList<WindowMatch> match(const QList<WindowSelector>& selectors, const QList<WindowInfo>& windows,
                         const QList<UserMatchRule>& userRules) {
    const RuleContext context = collectRuleCandidates(selectors, windows, userRules);
    const OrderedEdges edges = buildOrderedEdges(context.candidatesByRule);
    const int targetMatches = computeTargetMatches(edges, static_cast<int>(windows.size()));

    SolveContext solveContext;
    solveContext.edgesByPosition = &edges.byPosition;
    solveContext.windowCount = static_cast<int>(windows.size());
    solveContext.targetMatches = targetMatches;
    SolveResult solution;
    if (targetMatches > 0) {
        solution = solveAssignments(&solveContext, 0, {});
    } else {
        solution.valid = true;
    }

    QList<WindowMatch> matches = initialMatches(selectors.size());
    QSet<int> consumed;
    applySolvedMatches(edges, solution, windows, solveContext.budgetExceeded, &matches, &consumed);
    finalizeWeakMatches(selectors, windows, context, &matches, &consumed);
    return matches;
}

} // namespace WindowMatcher
