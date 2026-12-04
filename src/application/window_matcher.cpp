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
    QList<int> profile; // Exact=2, High=1, sem aresta=0, na ordem ordenada dos selectores.
    QList<int> choice;  // janela por posição ordenada, -1 quando não atribuída.
    // (posição ordenada, janela) observados em todas as atribuições óptimas deste estado.
    QSet<QPair<int, int>> possible;
};

// Guardas determinísticas: limite de estados e de trabalho na poda. Não garantem
// cobertura de qualquer grafo — apenas limitam tempo e memória. Em caso de
// esgotamento, nada é promovido e as arestas fortes ficam "ambiguous".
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

// Poda: cardinalidade máxima alcançável a partir desta posição com as janelas livres.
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
            if (owner[edge.windowIndex] == -1 || self(self, owner[edge.windowIndex], seen)) {
                owner[edge.windowIndex] = rulePos;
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

QList<WindowMatch> match(const QList<WindowSelector>& selectors, const QList<WindowInfo>& windows,
                         const QList<UserMatchRule>& userRules) {
    QHash<QString, const UserMatchRule*> rulesById;
    for (const UserMatchRule& rule : userRules) {
        if (rule.enabled && hasUserRuleIdentity(rule)) {
            rulesById.insert(rule.id, &rule);
        }
    }

    // Ordinal is the position inside the per-app group of the live stacking order.
    QList<int> ordinalsByDesktopFile(windows.size(), -1);
    QList<int> ordinalsByResourceClass(windows.size(), -1);
    QHash<QString, int> nextDesktopOrdinal;
    QHash<QString, int> nextResourceOrdinal;
    for (int i = 0; i < windows.size(); ++i) {
        if (!eligible(windows.at(i))) {
            continue;
        }
        const WindowInfo& window = windows.at(i);
        if (hasUsableDesktopFileName(window.desktopFileName)) {
            const int ordinal = nextDesktopOrdinal.value(window.desktopFileName, 0);
            ordinalsByDesktopFile.replace(i, ordinal);
            nextDesktopOrdinal.insert(window.desktopFileName, ordinal + 1);
        }
        if (!window.resourceClass.isEmpty()) {
            const int ordinal = nextResourceOrdinal.value(window.resourceClass, 0);
            ordinalsByResourceClass.replace(i, ordinal);
            nextResourceOrdinal.insert(window.resourceClass, ordinal + 1);
        }
    }

    QList<QList<Candidate>> candidatesByRule;
    QList<bool> appPresentByRule;
    candidatesByRule.reserve(selectors.size());
    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        const WindowSelector& selector = selectors.at(ruleIndex);
        const UserMatchRule* userRule =
            selector.userRuleId.isEmpty() ? nullptr : rulesById.value(selector.userRuleId, nullptr);
        int ruleWindow = -1;
        if (userRule != nullptr) {
            for (int i = 0; i < windows.size(); ++i) {
                if (!eligible(windows.at(i)) || !userRuleMatches(*userRule, windows.at(i))) {
                    continue;
                }
                if (!sameAppIdentity(selector, windows.at(i))) {
                    continue;
                }
                if (ruleWindow >= 0) {
                    ruleWindow = -1; // several candidates: the rule produces no edge
                    break;
                }
                ruleWindow = i;
            }
        }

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
            if (ruleWindow != i) {
                continue;
            }
            const QString reason = userRuleReason(selector.userRuleId);
            if (scoring.confidence == MatchConfidence::Exact) {
                continue; // legacy identity keeps its Exact rank and reason
            }
            if (scoring.confidence == MatchConfidence::High) {
                candidates.last().reason = reason;
            } else {
                candidates.append({i, MatchConfidence::High, reason});
            }
        }
        candidatesByRule.append(candidates);
        appPresentByRule.append(appPresent);
    }

    // Apenas arestas Exact/High entram no grafo; Weak/Probable nunca são promovidas.
    QList<QList<Edge>> edgesByRule;
    edgesByRule.reserve(selectors.size());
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
    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        order.append(ruleIndex);
    }
    std::stable_sort(order.begin(), order.end(), [&edgesByRule](int left, int right) {
        if (edgesByRule.at(left).size() != edgesByRule.at(right).size()) {
            return edgesByRule.at(left).size() < edgesByRule.at(right).size();
        }
        return left < right;
    });
    QList<QList<Edge>> edgesByPosition;
    for (int ruleIndex : order) {
        edgesByPosition.append(edgesByRule.at(ruleIndex));
    }

    // Cardinalidade máxima por caminhos aumentantes, determinística na ordem dos selectores.
    QList<int> owner(windows.size(), -1);
    const auto assign = [&](const auto& self, int rulePos, QSet<int>& seen) -> bool {
        for (const Edge& edge : edgesByPosition.at(rulePos)) {
            if (seen.contains(edge.windowIndex)) {
                continue;
            }
            seen.insert(edge.windowIndex);
            if (owner[edge.windowIndex] == -1 || self(self, owner[edge.windowIndex], seen)) {
                owner[edge.windowIndex] = rulePos;
                return true;
            }
        }
        return false;
    };
    int targetMatches = 0;
    for (int rulePos = 0; rulePos < order.size(); ++rulePos) {
        QSet<int> seen;
        if (assign(assign, rulePos, seen)) {
            ++targetMatches;
        }
    }

    int budgetUsed = 0;
    int workUsed = 0;
    bool budgetExceeded = false;
    QHash<QByteArray, SolveResult> memo;
    const auto solve = [&](const auto& self, int pos, const QList<int>& used) -> SolveResult {
        if (budgetExceeded) {
            return {};
        }
        if (pos >= order.size()) {
            SolveResult done;
            done.valid = used.size() == targetMatches;
            return done;
        }
        const QByteArray key = stateKey(pos, used);
        if (memo.contains(key)) {
            return memo.value(key);
        }
        if (++budgetUsed > kSearchBudget) {
            budgetExceeded = true;
            return {};
        }

        const int required = targetMatches - used.size();
        const int maximum = matchingBound(pos, used, windows.size(), edgesByPosition, workUsed);
        if (maximum < 0) {
            budgetExceeded = true;
            return {};
        }
        SolveResult best;
        if (required < 0 || maximum < required) {
            return {};
        }

        QList<QPair<int, int>> options{{0, -1}};
        if (required > 0) {
            for (const Edge& edge : edgesByPosition.at(pos)) {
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
            // Um rank inferior nesta posição nunca pode igualar o melhor perfil encontrado.
            if (best.valid && rank < best.profile.constFirst()) {
                break;
            }
            QList<int> nextUsed = used;
            if (windowIndex >= 0) {
                const auto at = std::lower_bound(nextUsed.begin(), nextUsed.end(), windowIndex);
                nextUsed.insert(at, windowIndex);
            }
            const SolveResult child = self(self, pos + 1, nextUsed);
            if (!child.valid) {
                if (budgetExceeded) {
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
            if (budgetExceeded) {
                break;
            }
        }
        memo.insert(key, best);
        return best;
    };

    SolveResult solution;
    if (targetMatches > 0) {
        solution = solve(solve, 0, {});
    } else {
        solution.valid = true;
    }

    QSet<int> differing;
    QHash<int, QSet<int>> observedValues;
    for (const auto& value : solution.possible) {
        observedValues[value.first].insert(value.second);
    }
    for (auto it = observedValues.constBegin(); it != observedValues.constEnd(); ++it) {
        if (it.value().size() > 1) {
            differing.insert(it.key());
        }
    }

    QList<WindowMatch> matches;
    matches.reserve(selectors.size());
    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        WindowMatch result;
        result.ruleIndex = ruleIndex;
        matches.append(result);
    }

    QSet<int> consumed;
    if (budgetExceeded || !solution.valid) {
        for (int pos = 0; pos < order.size(); ++pos) {
            if (!edgesByPosition.at(pos).isEmpty()) {
                matches[order.at(pos)].reason = QStringLiteral("ambiguous");
            }
        }
    } else {
        for (int pos = 0; pos < order.size(); ++pos) {
            if (differing.contains(pos)) {
                matches[order.at(pos)].reason = QStringLiteral("ambiguous");
                continue;
            }
            const int windowIndex = solution.choice.value(pos, -1);
            if (windowIndex < 0) {
                continue;
            }
            const QList<Edge>& edges = edgesByPosition.at(pos);
            for (const Edge& edge : edges) {
                if (edge.windowIndex == windowIndex) {
                    WindowMatch& result = matches[order.at(pos)];
                    result.windowIndex = edge.windowIndex;
                    result.matchedWindowId = windows.at(edge.windowIndex).id;
                    result.confidence = edge.confidence;
                    result.reason = edge.reason;
                    consumed.insert(edge.windowIndex);
                    break;
                }
            }
        }
    }

    // Weak/Probable mantêm-se não resolvidas para movimentação, com os mesmos motivos de antes.
    for (int ruleIndex = 0; ruleIndex < selectors.size(); ++ruleIndex) {
        WindowMatch& result = matches[ruleIndex];
        if (!result.reason.isEmpty()) {
            continue;
        }
        QList<Candidate> weakCandidates;
        for (const Candidate& candidate : candidatesByRule.at(ruleIndex)) {
            if (!consumed.contains(candidate.windowIndex) && !isStrong(candidate.confidence)) {
                weakCandidates.append(candidate);
            }
        }
        const WindowSelector& selector = selectors.at(ruleIndex);
        if (!appPresentByRule.at(ruleIndex) &&
            (hasUsableDesktopFileName(selector.desktopFileName) ||
             !selector.resourceClass.isEmpty())) {
            result.reason = QStringLiteral("missing-application");
            continue;
        }
        if (weakCandidates.isEmpty()) {
            result.reason = QStringLiteral("no-candidate");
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
            continue;
        }
        const Candidate& winner = bestCandidates.constFirst();
        result.windowIndex = winner.windowIndex;
        result.matchedWindowId = windows.at(winner.windowIndex).id;
        result.confidence = winner.confidence;
        result.reason = winner.reason;
        consumed.insert(winner.windowIndex);
    }

    return matches;
}

} // namespace WindowMatcher
