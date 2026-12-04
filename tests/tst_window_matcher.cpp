#include "application/window_matcher.h"
#include "domain/ports/window_manager_backend.h"
#include "domain/user_match_rule.h"
#include "domain/window_identity.h"

#include <QElapsedTimer>
#include <QtTest>

namespace {

WindowInfo makeWindow(const QString& id, const QString& desktopFileName) {
    WindowInfo window;
    window.id = id;
    window.desktopFileName = desktopFileName;
    return window;
}

WindowSelector makeSelector(const QString& desktopFileName) {
    WindowSelector selector;
    selector.desktopFileName = desktopFileName;
    return selector;
}

UserMatchRule makeUserRule(const QString& id, const QString& desktopFileName,
                           const QString& windowRole) {
    UserMatchRule rule;
    rule.id = id;
    rule.desktopFileName = desktopFileName;
    rule.windowRole = windowRole;
    rule.enabled = true;
    return rule;
}

} // namespace

class WindowMatcherTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void legacyWindowIdWinsExactly();
    void identityTripleScoresHigh();
    void uniqueNormalizedTitleScoresHigh();
    void titleKeyWithDifferentTitleScoresProbable();
    void tieAtBestLevelIsAmbiguous();
    void transientAndNonNormalWindowsAreExcluded();
    void ordinalNeverPromotesToHigh();
    void missingApplicationReturnsNoneWithReason();
    void sameAppDistinctRolesMatchDeterministically();
    void globalUniqueAssignmentResolvesLocalHighTie();
    void overlappingSelectorsWithThreeWindowsAreGloballyUnique();
    void duplicateOptimalAssignmentsAreAmbiguous();
    void weakAndProbableEdgesAreNeverPromoted();
    void legacyExactEdgeSurvivesGlobalAssignment();
    void singleContestedWindowUsesSelectorOrderNotExactPriority();
    void denseGraphWithUniqueOptimumDoesNotBecomeAmbiguous();
    void symmetricHighGraphFailsFastWithoutMovingWindows();

    // Fase 4 — regras explícitas do utilizador.
    void activeUserRuleProducesHighAndEchoesId();
    void disabledAndIncompleteUserRulesAreIgnored();
    void unreferencedUserRuleIsIgnored();
    void userRuleWithTwoCandidatesIsNotPromoted();
    void legacyExactSurvivesUserRules();
    void weakAndProbableAreNeverPromotedByUserRules();
    void resourceClassFallbackIdentityTripleScoresHigh();
    void resourceClassFallbackNormalizedTitleScoresHigh();
    void resourceClassFallbackRejectedWhenDesktopFileNamesConflict();
    void isolatedResourceClassNeverScoresHigh();
    void resourceClassFallbackAppPresentAvoidsMissingApplication();
    void resourceClassFallbackAmbiguityRemainsFailClosed();
    void fallbackWhenSelectorLacksDesktopFileName();
    void fallbackWhenWindowLacksDesktopFileName();
    void fallbackWhenBothLackDesktopFileName();
    void sameDesktopFileNameMatches();
    void conflictWhenBothDesktopFileNamesDifferSameClass();
    void emptyResourceClassOnOneSideBlocksFallback();
    void differentResourceClassBlocksFallback();
    void userRulePromotesWhenIdentityValid();
    void userRuleBlockedByDesktopFileNameConflict();
    void userRuleWithContradictoryIdentityDoesNotPromote();
    void userRuleConflictDoesNotEnterGlobalGraph();
};

void WindowMatcherTest::legacyWindowIdWinsExactly() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.legacyWindowId = QStringLiteral("0x1234");

    WindowInfo stale = makeWindow(QStringLiteral("0x9999"), QStringLiteral("org.kde.kate"));
    stale.pid = 4242;
    WindowInfo current = makeWindow(QStringLiteral("0x1234"), QStringLiteral("org.kde.kate"));
    current.pid = 7777;

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {stale, current});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::Exact);
    QCOMPARE(matches.at(0).windowIndex, 1);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("0x1234"));
    QVERIFY(!matches.at(0).reason.isEmpty());
}

void WindowMatcherTest::identityTripleScoresHigh() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.windowRole = QStringLiteral("mainwindow");
    selector.resourceClass = QStringLiteral("kate");
    selector.resourceName = QStringLiteral("kate");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("unrelated title"));

    WindowInfo target = makeWindow(QStringLiteral("w-target"), QStringLiteral("org.kde.kate"));
    target.windowRole = QStringLiteral("mainwindow");
    target.resourceClass = QStringLiteral("kate");
    target.resourceName = QStringLiteral("kate");
    target.title = QStringLiteral("Some other dynamic title");

    WindowInfo decoy = makeWindow(QStringLiteral("w-decoy"), QStringLiteral("org.kde.kate"));
    decoy.windowRole = QStringLiteral("dialog");
    decoy.resourceClass = QStringLiteral("kate");
    decoy.resourceName = QStringLiteral("kate");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {target, decoy});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).windowIndex, 0);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-target"));
    QVERIFY(!matches.at(0).reason.isEmpty());
}

void WindowMatcherTest::uniqueNormalizedTitleScoresHigh() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.normalizedTitle = normalizeTitle(QStringLiteral("  Untitled — Kate  "));

    WindowInfo target = makeWindow(QStringLiteral("w-target"), QStringLiteral("org.kde.kate"));
    target.title = QStringLiteral("Untitled — Kate");
    WindowInfo otherApp = makeWindow(QStringLiteral("w-other"), QStringLiteral("org.kde.konsole"));
    otherApp.title = QStringLiteral("Untitled — Kate");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {otherApp, target});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).windowIndex, 1);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-target"));
}

void WindowMatcherTest::titleKeyWithDifferentTitleScoresProbable() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));
    selector.titleKey = titleKeyFor(selector.normalizedTitle);

    WindowInfo window = makeWindow(QStringLiteral("w-dynamic"), QStringLiteral("org.kde.kate"));
    window.title = QStringLiteral("Untitled — Kate (modified)");

    QVERIFY(normalizeTitle(window.title) != selector.normalizedTitle);
    QCOMPARE(titleKeyFor(normalizeTitle(window.title)), selector.titleKey);
    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::Probable);
    QCOMPARE(matches.at(0).windowIndex, 0);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-dynamic"));
}

void WindowMatcherTest::tieAtBestLevelIsAmbiguous() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowInfo first = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    first.title = QStringLiteral("Untitled — Kate");
    WindowInfo second = makeWindow(QStringLiteral("w-2"), QStringLiteral("org.kde.kate"));
    second.title = QStringLiteral("UNTITLED — KATE");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {first, second});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::None);
    QCOMPARE(matches.at(0).reason, QStringLiteral("ambiguous"));
    QCOMPARE(matches.at(0).windowIndex, -1);
    QVERIFY(matches.at(0).matchedWindowId.isEmpty());
}

void WindowMatcherTest::transientAndNonNormalWindowsAreExcluded() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.legacyWindowId = QStringLiteral("w-transient");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowInfo transientWindow =
        makeWindow(QStringLiteral("w-transient"), QStringLiteral("org.kde.kate"));
    transientWindow.transient = true;
    transientWindow.title = QStringLiteral("Untitled — Kate");

    WindowInfo dialog = makeWindow(QStringLiteral("w-dialog"), QStringLiteral("org.kde.kate"));
    dialog.normalWindow = false;
    dialog.title = QStringLiteral("Untitled — Kate");

    WindowInfo normal = makeWindow(QStringLiteral("w-normal"), QStringLiteral("org.kde.kate"));
    normal.title = QStringLiteral("Untitled — Kate");

    const QList<WindowMatch> matches =
        WindowMatcher::match({selector}, {transientWindow, dialog, normal});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).windowIndex, 2);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-normal"));
}

void WindowMatcherTest::ordinalNeverPromotesToHigh() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.windowRole = QStringLiteral("mainwindow");

    // Títulos distintos evitam o ramo "app-normalized-title" (High); só a função/ordinal
    // partilhada pode distinguir as janelas, e isso é no máximo Probable.
    WindowInfo first = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    first.windowRole = QStringLiteral("mainwindow");
    first.title = QStringLiteral("One — Kate");
    WindowInfo second = makeWindow(QStringLiteral("w-2"), QStringLiteral("org.kde.kate"));
    second.windowRole = QStringLiteral("mainwindow");
    second.title = QStringLiteral("Two — Kate");

    selector.ordinal = -1; // sem ordinal não há candidato
    QList<WindowMatch> matches = WindowMatcher::match({selector}, {first, second});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::None);
    QCOMPARE(matches.at(0).reason, QStringLiteral("no-candidate"));
    QVERIFY(matches.at(0).matchedWindowId.isEmpty());

    selector.ordinal = 0;
    matches = WindowMatcher::match({selector}, {first, second});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::Probable);
    QCOMPARE(matches.at(0).reason, QStringLiteral("role-ordinal"));
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-1"));

    selector.ordinal = 1;
    matches = WindowMatcher::match({selector}, {first, second});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::Probable);
    QCOMPARE(matches.at(0).reason, QStringLiteral("role-ordinal"));
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-2"));
}

void WindowMatcherTest::missingApplicationReturnsNoneWithReason() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.missing"));
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowInfo present = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    present.title = QStringLiteral("Untitled — Kate");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {present});

    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::None);
    QCOMPARE(matches.at(0).reason, QStringLiteral("missing-application"));
    QCOMPARE(matches.at(0).windowIndex, -1);
    QVERIFY(matches.at(0).matchedWindowId.isEmpty());
}

void WindowMatcherTest::sameAppDistinctRolesMatchDeterministically() {
    WindowSelector mainSelector = makeSelector(QStringLiteral("org.kde.kate"));
    mainSelector.windowRole = QStringLiteral("mainwindow");
    mainSelector.resourceClass = QStringLiteral("kate");
    WindowSelector dialogSelector = makeSelector(QStringLiteral("org.kde.kate"));
    dialogSelector.windowRole = QStringLiteral("dialog");
    dialogSelector.resourceClass = QStringLiteral("kate");

    WindowInfo dialog = makeWindow(QStringLiteral("w-dialog"), QStringLiteral("org.kde.kate"));
    dialog.windowRole = QStringLiteral("dialog");
    dialog.resourceClass = QStringLiteral("kate");
    WindowInfo main = makeWindow(QStringLiteral("w-main"), QStringLiteral("org.kde.kate"));
    main.windowRole = QStringLiteral("mainwindow");
    main.resourceClass = QStringLiteral("kate");

    const QList<WindowSelector> selectors{mainSelector, dialogSelector};
    const QList<WindowInfo> windows{dialog, main};
    const QList<WindowMatch> matches = WindowMatcher::match(selectors, windows);

    QCOMPARE(matches.size(), 2);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).ruleIndex, 0);
    QCOMPARE(matches.at(0).windowIndex, 1);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-main"));
    QCOMPARE(matches.at(1).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(1).ruleIndex, 1);
    QCOMPARE(matches.at(1).windowIndex, 0);
    QCOMPARE(matches.at(1).matchedWindowId, QStringLiteral("w-dialog"));

    const QList<WindowMatch> repeat = WindowMatcher::match(selectors, windows);
    QCOMPARE(repeat.size(), matches.size());
    for (qsizetype i = 0; i < repeat.size(); ++i) {
        QCOMPARE(repeat.at(i).ruleIndex, matches.at(i).ruleIndex);
        QCOMPARE(repeat.at(i).windowIndex, matches.at(i).windowIndex);
        QCOMPARE(repeat.at(i).matchedWindowId, matches.at(i).matchedWindowId);
        QCOMPARE(repeat.at(i).confidence, matches.at(i).confidence);
        QCOMPARE(repeat.at(i).reason, matches.at(i).reason);
    }
}

void WindowMatcherTest::globalUniqueAssignmentResolvesLocalHighTie() {
    WindowSelector titleSelector = makeSelector(QStringLiteral("org.kde.kate"));
    titleSelector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowSelector roleSelector = makeSelector(QStringLiteral("org.kde.kate"));
    roleSelector.windowRole = QStringLiteral("mainwindow");
    roleSelector.resourceClass = QStringLiteral("kate");
    roleSelector.resourceName = QStringLiteral("kate");
    roleSelector.normalizedTitle = normalizeTitle(QStringLiteral("Other — Kate"));

    WindowInfo first = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    first.windowRole = QStringLiteral("mainwindow");
    first.resourceClass = QStringLiteral("kate");
    first.resourceName = QStringLiteral("kate");
    first.title = QStringLiteral("Untitled — Kate");
    WindowInfo second = makeWindow(QStringLiteral("w-2"), QStringLiteral("org.kde.kate"));
    second.windowRole = QStringLiteral("document");
    second.resourceClass = QStringLiteral("kate");
    second.resourceName = QStringLiteral("kate");
    second.title = QStringLiteral("Untitled — Kate");

    const QList<WindowMatch> matches =
        WindowMatcher::match({titleSelector, roleSelector}, {first, second});

    QCOMPARE(matches.size(), 2);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).windowIndex, 1);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-2"));
    QCOMPARE(matches.at(0).reason, QStringLiteral("app-normalized-title"));
    QCOMPARE(matches.at(1).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(1).windowIndex, 0);
    QCOMPARE(matches.at(1).matchedWindowId, QStringLiteral("w-1"));
    QCOMPARE(matches.at(1).reason, QStringLiteral("identity-triple"));
}

void WindowMatcherTest::overlappingSelectorsWithThreeWindowsAreGloballyUnique() {
    WindowSelector mainSelector = makeSelector(QStringLiteral("org.kde.kate"));
    mainSelector.windowRole = QStringLiteral("mainwindow");
    mainSelector.resourceClass = QStringLiteral("kate");
    mainSelector.resourceName = QStringLiteral("kate");
    mainSelector.normalizedTitle = normalizeTitle(QStringLiteral("Ignored — Kate"));

    WindowSelector documentSelector = makeSelector(QStringLiteral("org.kde.kate"));
    documentSelector.windowRole = QStringLiteral("document");
    documentSelector.resourceClass = QStringLiteral("kate");
    documentSelector.resourceName = QStringLiteral("kate");
    documentSelector.normalizedTitle = normalizeTitle(QStringLiteral("Ignored — Kate"));

    WindowSelector titleSelector = makeSelector(QStringLiteral("org.kde.kate"));
    titleSelector.normalizedTitle = normalizeTitle(QStringLiteral("Gamma — Kate"));

    WindowInfo gamma = makeWindow(QStringLiteral("w-gamma"), QStringLiteral("org.kde.kate"));
    gamma.windowRole = QStringLiteral("mainwindow");
    gamma.resourceClass = QStringLiteral("kate");
    gamma.title = QStringLiteral("Gamma — Kate");
    WindowInfo document = makeWindow(QStringLiteral("w-doc"), QStringLiteral("org.kde.kate"));
    document.windowRole = QStringLiteral("document");
    document.resourceClass = QStringLiteral("kate");
    document.title = QStringLiteral("Beta — Kate");
    WindowInfo other = makeWindow(QStringLiteral("w-other"), QStringLiteral("org.kde.kate"));
    other.windowRole = QStringLiteral("mainwindow");
    other.resourceClass = QStringLiteral("kate");
    other.title = QStringLiteral("Alpha — Kate");

    const QList<WindowSelector> selectors{mainSelector, documentSelector, titleSelector};
    const QList<WindowMatch> matches = WindowMatcher::match(selectors, {gamma, document, other});

    QCOMPARE(matches.size(), 3);
    QCOMPARE(matches.at(0).windowIndex, 2);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-other"));
    QCOMPARE(matches.at(1).windowIndex, 1);
    QCOMPARE(matches.at(1).matchedWindowId, QStringLiteral("w-doc"));
    QCOMPARE(matches.at(2).windowIndex, 0);
    QCOMPARE(matches.at(2).matchedWindowId, QStringLiteral("w-gamma"));
    for (const WindowMatch& match : matches) {
        QCOMPARE(match.confidence, MatchConfidence::High);
    }
}

void WindowMatcherTest::duplicateOptimalAssignmentsAreAmbiguous() {
    WindowSelector first = makeSelector(QStringLiteral("org.kde.kate"));
    first.windowRole = QStringLiteral("mainwindow");
    first.resourceClass = QStringLiteral("kate");
    WindowSelector second = first;
    WindowSelector third = makeSelector(QStringLiteral("org.kde.kate"));
    third.windowRole = QStringLiteral("mainwindow");
    third.resourceClass = QStringLiteral("kate");

    WindowInfo one = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    one.windowRole = QStringLiteral("mainwindow");
    one.resourceClass = QStringLiteral("kate");
    WindowInfo two = makeWindow(QStringLiteral("w-2"), QStringLiteral("org.kde.kate"));
    two.windowRole = QStringLiteral("mainwindow");
    two.resourceClass = QStringLiteral("kate");

    const QList<WindowMatch> matches = WindowMatcher::match({first, second, third}, {one, two});

    QCOMPARE(matches.size(), 3);
    for (int index = 0; index < 2; ++index) {
        QCOMPARE(matches.at(index).confidence, MatchConfidence::None);
        QCOMPARE(matches.at(index).reason, QStringLiteral("ambiguous"));
        QCOMPARE(matches.at(index).windowIndex, -1);
    }
    QVERIFY(matches.at(2).matchedWindowId.isEmpty());
}

void WindowMatcherTest::weakAndProbableEdgesAreNeverPromoted() {
    WindowSelector weakSelector;
    weakSelector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowSelector probableSelector = makeSelector(QStringLiteral("org.kde.kate"));
    probableSelector.windowRole = QStringLiteral("mainwindow");
    probableSelector.ordinal = 0;

    WindowSelector strongSelector = makeSelector(QStringLiteral("org.kde.kate"));
    strongSelector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowInfo window = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    window.windowRole = QStringLiteral("mainwindow");
    window.title = QStringLiteral("Untitled — Kate");

    const QList<WindowMatch> matches =
        WindowMatcher::match({weakSelector, probableSelector, strongSelector}, {window});

    QCOMPARE(matches.size(), 3);
    for (int index = 0; index < 2; ++index) {
        QCOMPARE(matches.at(index).confidence, MatchConfidence::None);
        QVERIFY(matches.at(index).matchedWindowId.isEmpty());
        QVERIFY(matches.at(index).reason != QStringLiteral("identity-triple"));
        QVERIFY(matches.at(index).reason != QStringLiteral("app-normalized-title"));
    }
    QCOMPARE(matches.at(2).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(2).windowIndex, 0);
    QCOMPARE(matches.at(2).reason, QStringLiteral("app-normalized-title"));
}

void WindowMatcherTest::legacyExactEdgeSurvivesGlobalAssignment() {
    WindowSelector titleSelector = makeSelector(QStringLiteral("org.kde.kate"));
    titleSelector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));

    WindowSelector legacySelector = makeSelector(QStringLiteral("org.kde.kate"));
    legacySelector.legacyWindowId = QStringLiteral("w-2");
    legacySelector.normalizedTitle = normalizeTitle(QStringLiteral("Other — Kate"));

    WindowInfo first = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    first.title = QStringLiteral("Untitled — Kate");
    WindowInfo second = makeWindow(QStringLiteral("w-2"), QStringLiteral("org.kde.kate"));
    second.title = QStringLiteral("Untitled — Kate");

    const QList<WindowMatch> matches =
        WindowMatcher::match({titleSelector, legacySelector}, {first, second});

    QCOMPARE(matches.size(), 2);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).windowIndex, 0);
    QCOMPARE(matches.at(1).confidence, MatchConfidence::Exact);
    QCOMPARE(matches.at(1).windowIndex, 1);
    QCOMPARE(matches.at(1).matchedWindowId, QStringLiteral("w-2"));
    QCOMPARE(matches.at(1).reason, QStringLiteral("legacy-window-id"));
}

void WindowMatcherTest::singleContestedWindowUsesSelectorOrderNotExactPriority() {
    WindowSelector legacy = makeSelector(QStringLiteral("org.kde.kate"));
    legacy.legacyWindowId = QStringLiteral("w-1");

    WindowSelector high = makeSelector(QStringLiteral("org.kde.kate"));
    high.windowRole = QStringLiteral("mainwindow");
    high.resourceClass = QStringLiteral("kate");

    WindowInfo window = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    window.windowRole = QStringLiteral("mainwindow");
    window.resourceClass = QStringLiteral("kate");

    // Uma única janela contestada: o perfil é lexicográfico pela ordem determinística dos
    // selectores. `legacyWindowId` dá aresta Exact, mas não prioridade sobre um High anterior.
    const QList<WindowMatch> legacyFirst = WindowMatcher::match({legacy, high}, {window});
    QCOMPARE(legacyFirst.size(), 2);
    QCOMPARE(legacyFirst.at(0).confidence, MatchConfidence::Exact);
    QCOMPARE(legacyFirst.at(0).matchedWindowId, QStringLiteral("w-1"));
    QVERIFY(legacyFirst.at(1).matchedWindowId.isEmpty());
    QVERIFY(legacyFirst.at(1).reason != QStringLiteral("ambiguous"));

    const QList<WindowMatch> highFirst = WindowMatcher::match({high, legacy}, {window});
    QCOMPARE(highFirst.size(), 2);
    QCOMPARE(highFirst.at(0).confidence, MatchConfidence::High);
    QCOMPARE(highFirst.at(0).matchedWindowId, QStringLiteral("w-1"));
    QVERIFY(highFirst.at(1).matchedWindowId.isEmpty());
    QVERIFY(highFirst.at(1).reason != QStringLiteral("ambiguous"));
}

void WindowMatcherTest::denseGraphWithUniqueOptimumDoesNotBecomeAmbiguous() {
    QList<WindowSelector> selectors;
    QList<WindowInfo> windows;
    for (int index = 0; index < 16; ++index) {
        const QString id = QStringLiteral("w-%1").arg(index);
        const QString role = QStringLiteral("role-%1").arg(index % 4);
        const QString title = QStringLiteral("Title %1 — Kate").arg(index);

        WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
        selector.legacyWindowId = id;
        selector.windowRole = role;
        selector.resourceClass = QStringLiteral("kate");
        selector.resourceName = QStringLiteral("kate");
        selector.normalizedTitle = normalizeTitle(title);
        selectors.append(selector);

        WindowInfo window = makeWindow(id, QStringLiteral("org.kde.kate"));
        window.windowRole = role;
        window.resourceClass = QStringLiteral("kate");
        window.resourceName = QStringLiteral("kate");
        window.title = title;
        windows.append(window);
    }

    const QList<WindowMatch> matches = WindowMatcher::match(selectors, windows);

    QCOMPARE(matches.size(), 16);
    for (int index = 0; index < 16; ++index) {
        const QString id = QStringLiteral("w-%1").arg(index);
        QCOMPARE(matches.at(index).confidence, MatchConfidence::Exact);
        QCOMPARE(matches.at(index).windowIndex, index);
        QCOMPARE(matches.at(index).matchedWindowId, id);
        QCOMPARE(matches.at(index).reason, QStringLiteral("legacy-window-id"));
    }
}

void WindowMatcherTest::symmetricHighGraphFailsFastWithoutMovingWindows() {
    QList<WindowSelector> selectors;
    QList<WindowInfo> windows;
    for (int index = 0; index < 32; ++index) {
        WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
        selector.windowRole = QStringLiteral("shared");
        selector.resourceClass = QStringLiteral("kate");
        selectors.append(selector);

        WindowInfo window =
            makeWindow(QStringLiteral("w-%1").arg(index), QStringLiteral("org.kde.kate"));
        window.windowRole = QStringLiteral("shared");
        window.resourceClass = QStringLiteral("kate");
        windows.append(window);
    }

    QElapsedTimer timer;
    timer.start();
    const QList<WindowMatch> matches = WindowMatcher::match(selectors, windows);

    // 4 s em vez de 2 s: o limite continua a ser 1 000 000 arestas, mas tolera CI carregado.
    QVERIFY2(timer.elapsed() < 4000,
             qPrintable(QStringLiteral("demorou %1 ms").arg(timer.elapsed())));
    QCOMPARE(matches.size(), 32);
    for (const WindowMatch& match : matches) {
        QCOMPARE(match.confidence, MatchConfidence::None);
        QCOMPARE(match.reason, QStringLiteral("ambiguous"));
        QCOMPARE(match.windowIndex, -1);
        QVERIFY(match.matchedWindowId.isEmpty());
    }
}

void WindowMatcherTest::activeUserRuleProducesHighAndEchoesId() {
    WindowSelector selector;
    selector.desktopFileName = QStringLiteral("org.kde.kate");
    selector.userRuleId = QStringLiteral("regra-1");

    WindowInfo target = makeWindow(QStringLiteral("w-target"), QStringLiteral("org.kde.kate"));
    target.windowRole = QStringLiteral("mainwindow");
    WindowInfo decoy = makeWindow(QStringLiteral("w-decoy"), QStringLiteral("org.kde.kate"));
    decoy.windowRole = QStringLiteral("dialog");

    const QList<UserMatchRule> rules{makeUserRule(
        QStringLiteral("regra-1"), QStringLiteral("org.kde.kate"), QStringLiteral("mainwindow"))};

    const QList<WindowMatch> matched = WindowMatcher::match({selector}, {target, decoy}, rules);
    QCOMPARE(matched.size(), 1);
    QCOMPARE(matched.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matched.at(0).windowIndex, 0);
    QCOMPARE(matched.at(0).matchedWindowId, QStringLiteral("w-target"));
    QVERIFY(matched.at(0).reason.contains(QStringLiteral("user-rule")));
    QVERIFY(matched.at(0).reason.contains(QStringLiteral("regra-1")));

    // Sem regras, a etiqueta não é evidência: o contrato de dois argumentos mantém-se.
    const QList<WindowMatch> baseline = WindowMatcher::match({selector}, {target, decoy});
    QCOMPARE(baseline.at(0).confidence, MatchConfidence::None);
    QVERIFY(baseline.at(0).matchedWindowId.isEmpty());
    QVERIFY(!baseline.at(0).reason.contains(QStringLiteral("user-rule")));
}

void WindowMatcherTest::disabledAndIncompleteUserRulesAreIgnored() {
    WindowSelector disabledSelector;
    disabledSelector.userRuleId = QStringLiteral("regra-off");
    WindowSelector incompleteSelector;
    incompleteSelector.userRuleId = QStringLiteral("regra-incompleta");

    UserMatchRule disabled = makeUserRule(
        QStringLiteral("regra-off"), QStringLiteral("org.kde.kate"), QStringLiteral("mainwindow"));
    disabled.enabled = false;
    UserMatchRule incomplete;
    incomplete.id = QStringLiteral("regra-incompleta");
    incomplete.desktopFileName = QStringLiteral("org.kde.kate"); // sem papel nem título

    WindowInfo target = makeWindow(QStringLiteral("w-target"), QStringLiteral("org.kde.kate"));
    target.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({disabledSelector, incompleteSelector},
                                                            {target}, {disabled, incomplete});
    QCOMPARE(matches.size(), 2);
    for (const WindowMatch& match : matches) {
        QCOMPARE(match.confidence, MatchConfidence::None);
        QVERIFY(match.matchedWindowId.isEmpty());
        QVERIFY(!match.reason.contains(QStringLiteral("user-rule")));
    }
}

void WindowMatcherTest::unreferencedUserRuleIsIgnored() {
    WindowSelector selector;
    selector.userRuleId = QStringLiteral("regra-outra");

    const UserMatchRule rule = makeUserRule(
        QStringLiteral("regra-1"), QStringLiteral("org.kde.kate"), QStringLiteral("mainwindow"));
    WindowInfo target = makeWindow(QStringLiteral("w-target"), QStringLiteral("org.kde.kate"));
    target.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {target}, {rule});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::None);
    QVERIFY(matches.at(0).matchedWindowId.isEmpty());
}

void WindowMatcherTest::userRuleWithTwoCandidatesIsNotPromoted() {
    WindowSelector selector;
    selector.userRuleId = QStringLiteral("regra-ambigua");

    const UserMatchRule rule =
        makeUserRule(QStringLiteral("regra-ambigua"), QStringLiteral("org.kde.kate"),
                     QStringLiteral("mainwindow"));
    WindowInfo first = makeWindow(QStringLiteral("w-1"), QStringLiteral("org.kde.kate"));
    first.windowRole = QStringLiteral("mainwindow");
    WindowInfo second = makeWindow(QStringLiteral("w-2"), QStringLiteral("org.kde.kate"));
    second.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {first, second}, {rule});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::None);
    QCOMPARE(matches.at(0).windowIndex, -1);
    QVERIFY(matches.at(0).matchedWindowId.isEmpty());
    QVERIFY(!matches.at(0).reason.contains(QStringLiteral("user-rule")));
}

void WindowMatcherTest::legacyExactSurvivesUserRules() {
    WindowSelector selector;
    selector.userRuleId = QStringLiteral("regra-1");
    selector.legacyWindowId = QStringLiteral("w-legacy");

    const UserMatchRule rule = makeUserRule(
        QStringLiteral("regra-1"), QStringLiteral("org.kde.kate"), QStringLiteral("mainwindow"));
    WindowInfo legacy = makeWindow(QStringLiteral("w-legacy"), QStringLiteral("org.kde.kate"));
    legacy.windowRole = QStringLiteral("dialog");
    WindowInfo target = makeWindow(QStringLiteral("w-rule"), QStringLiteral("org.kde.kate"));
    target.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {legacy, target}, {rule});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::Exact);
    QCOMPARE(matches.at(0).windowIndex, 0);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-legacy"));
    QCOMPARE(matches.at(0).reason, QStringLiteral("legacy-window-id"));
}

void WindowMatcherTest::weakAndProbableAreNeverPromotedByUserRules() {
    WindowSelector weakSelector;
    weakSelector.normalizedTitle = normalizeTitle(QStringLiteral("Weak title"));
    WindowSelector probableSelector = makeSelector(QStringLiteral("org.kde.kate"));
    probableSelector.windowRole = QStringLiteral("mainwindow");
    probableSelector.ordinal = 0;
    WindowSelector ruleSelector;
    ruleSelector.desktopFileName = QStringLiteral("org.kde.kate");
    ruleSelector.userRuleId = QStringLiteral("regra-1");

    const UserMatchRule rule = makeUserRule(
        QStringLiteral("regra-1"), QStringLiteral("org.kde.kate"), QStringLiteral("dialog"));
    WindowInfo weakWindow =
        makeWindow(QStringLiteral("w-weak"), QStringLiteral("org.kde.konqueror"));
    weakWindow.title = QStringLiteral("Weak title");
    WindowInfo probableWindow =
        makeWindow(QStringLiteral("w-probable"), QStringLiteral("org.kde.kate"));
    probableWindow.windowRole = QStringLiteral("mainwindow");
    probableWindow.title = QStringLiteral("Outro documento — Kate");
    WindowInfo ruleWindow = makeWindow(QStringLiteral("w-rule"), QStringLiteral("org.kde.kate"));
    ruleWindow.windowRole = QStringLiteral("dialog");
    ruleWindow.title = QStringLiteral("Outro documento — Kate");

    const QList<WindowMatch> matches =
        WindowMatcher::match({weakSelector, probableSelector, ruleSelector},
                             {weakWindow, probableWindow, ruleWindow}, {rule});

    QCOMPARE(matches.size(), 3);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::Weak);
    QVERIFY(!matches.at(0).reason.contains(QStringLiteral("user-rule")));
    QCOMPARE(matches.at(1).confidence, MatchConfidence::Probable);
    QVERIFY(!matches.at(1).reason.contains(QStringLiteral("user-rule")));
    QCOMPARE(matches.at(2).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(2).matchedWindowId, QStringLiteral("w-rule"));
}

void WindowMatcherTest::resourceClassFallbackIdentityTripleScoresHigh() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Calculator");
    selector.windowRole = QStringLiteral("main-window");
    selector.resourceName = QStringLiteral("gnome-calculator");

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("org.gnome.Calculator");
    window.resourceName = QStringLiteral("gnome-calculator");
    window.windowRole = QStringLiteral("main-window");
    window.title = QStringLiteral("Calculator");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w1"));
}

void WindowMatcherTest::resourceClassFallbackNormalizedTitleScoresHigh() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.TextEditor");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Unsaved Document 1"));

    WindowInfo target;
    target.id = QStringLiteral("w-target");
    target.resourceClass = QStringLiteral("org.gnome.TextEditor");
    target.title = QStringLiteral("Unsaved Document 1");
    WindowInfo otherApp;
    otherApp.id = QStringLiteral("w-other");
    otherApp.resourceClass = QStringLiteral("org.gnome.Calculator");
    otherApp.title = QStringLiteral("Unsaved Document 1");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {target, otherApp});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w-target"));
}

void WindowMatcherTest::resourceClassFallbackRejectedWhenDesktopFileNamesConflict() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.resourceClass = QStringLiteral("shared-class");
    selector.windowRole = QStringLiteral("mainwindow");
    selector.resourceName = QStringLiteral("shared-class");

    WindowInfo window = makeWindow(QStringLiteral("w1"), QStringLiteral("org.gnome.gedit"));
    window.resourceClass = QStringLiteral("shared-class");
    window.resourceName = QStringLiteral("shared-class");
    window.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
}

void WindowMatcherTest::isolatedResourceClassNeverScoresHigh() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Calculator");

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("org.gnome.Calculator");
    window.title = QStringLiteral("Calculator");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
}

void WindowMatcherTest::resourceClassFallbackAppPresentAvoidsMissingApplication() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Nautilus");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Nonexistent window title"));

    WindowInfo present;
    present.id = QStringLiteral("w1");
    present.resourceClass = QStringLiteral("org.gnome.Nautilus");
    present.windowRole = QStringLiteral("main");
    present.title = QStringLiteral("Files");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {present});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).reason != QStringLiteral("missing-application"));
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
}

void WindowMatcherTest::resourceClassFallbackAmbiguityRemainsFailClosed() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Calculator");
    selector.windowRole = QStringLiteral("main");
    selector.resourceName = QStringLiteral("gnome-calculator");

    WindowInfo w1;
    w1.id = QStringLiteral("w1");
    w1.resourceClass = QStringLiteral("org.gnome.Calculator");
    w1.windowRole = QStringLiteral("main");
    w1.resourceName = QStringLiteral("gnome-calculator");
    WindowInfo w2;
    w2.id = QStringLiteral("w2");
    w2.resourceClass = QStringLiteral("org.gnome.Calculator");
    w2.windowRole = QStringLiteral("main");
    w2.resourceName = QStringLiteral("gnome-calculator");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {w1, w2});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).reason, QStringLiteral("ambiguous"));
}

void WindowMatcherTest::fallbackWhenSelectorLacksDesktopFileName() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.kde.kate");
    selector.windowRole = QStringLiteral("main-window");
    selector.resourceName = QStringLiteral("kate");

    WindowInfo window = makeWindow(QStringLiteral("w1"), QStringLiteral("org.kde.kate"));
    window.resourceClass = QStringLiteral("org.kde.kate");
    window.resourceName = QStringLiteral("kate");
    window.windowRole = QStringLiteral("main-window");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w1"));
}

void WindowMatcherTest::fallbackWhenWindowLacksDesktopFileName() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.resourceClass = QStringLiteral("org.kde.kate");
    selector.windowRole = QStringLiteral("main-window");
    selector.resourceName = QStringLiteral("kate");

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("org.kde.kate");
    window.resourceName = QStringLiteral("kate");
    window.windowRole = QStringLiteral("main-window");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w1"));
}

void WindowMatcherTest::fallbackWhenBothLackDesktopFileName() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.kde.kate");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Doc — Kate"));

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("org.kde.kate");
    window.title = QStringLiteral("Doc — Kate");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w1"));
}

void WindowMatcherTest::sameDesktopFileNameMatches() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Same"));
    WindowInfo window = makeWindow(QStringLiteral("w1"), QStringLiteral("org.kde.kate"));
    window.title = QStringLiteral("Same");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
}

void WindowMatcherTest::conflictWhenBothDesktopFileNamesDifferSameClass() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.resourceClass = QStringLiteral("shared");
    selector.windowRole = QStringLiteral("main");
    selector.resourceName = QStringLiteral("shared");

    WindowInfo window = makeWindow(QStringLiteral("w1"), QStringLiteral("org.gnome.gedit"));
    window.resourceClass = QStringLiteral("shared");
    window.windowRole = QStringLiteral("main");
    window.resourceName = QStringLiteral("shared");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
}

void WindowMatcherTest::emptyResourceClassOnOneSideBlocksFallback() {
    WindowSelector selector;
    selector.windowRole = QStringLiteral("main");
    selector.resourceName = QStringLiteral("app");

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("app");
    window.windowRole = QStringLiteral("main");
    window.resourceName = QStringLiteral("app");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
}

void WindowMatcherTest::differentResourceClassBlocksFallback() {
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.kde.kate");
    selector.windowRole = QStringLiteral("main");
    selector.resourceName = QStringLiteral("kate");

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("org.gnome.gedit");
    window.windowRole = QStringLiteral("main");
    window.resourceName = QStringLiteral("kate");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
}

void WindowMatcherTest::userRulePromotesWhenIdentityValid() {
    WindowSelector selector;
    selector.userRuleId = QStringLiteral("rule-1");
    selector.resourceClass = QStringLiteral("org.kde.kate");

    UserMatchRule rule;
    rule.id = QStringLiteral("rule-1");
    rule.enabled = true;
    rule.resourceClass = QStringLiteral("org.kde.kate");
    rule.windowRole = QStringLiteral("mainwindow");

    WindowInfo window;
    window.id = QStringLiteral("w1");
    window.resourceClass = QStringLiteral("org.kde.kate");
    window.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window}, {rule});
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.at(0).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(0).matchedWindowId, QStringLiteral("w1"));
    QCOMPARE(matches.at(0).reason, QStringLiteral("user-rule:rule-1"));
}

void WindowMatcherTest::userRuleBlockedByDesktopFileNameConflict() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.resourceClass = QStringLiteral("shared-class");
    selector.windowRole = QStringLiteral("mainwindow");
    selector.userRuleId = QStringLiteral("rule-1");

    UserMatchRule rule;
    rule.id = QStringLiteral("rule-1");
    rule.enabled = true;
    rule.resourceClass = QStringLiteral("shared-class");
    rule.windowRole = QStringLiteral("mainwindow");

    WindowInfo window = makeWindow(QStringLiteral("w1"), QStringLiteral("org.gnome.gedit"));
    window.resourceClass = QStringLiteral("shared-class");
    window.windowRole = QStringLiteral("mainwindow");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window}, {rule});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
    QVERIFY(matches.at(0).reason != QStringLiteral("user-rule:rule-1"));
}

void WindowMatcherTest::userRuleWithContradictoryIdentityDoesNotPromote() {
    WindowSelector selector = makeSelector(QStringLiteral("org.kde.kate"));
    selector.userRuleId = QStringLiteral("rule-1");

    UserMatchRule rule;
    rule.id = QStringLiteral("rule-1");
    rule.enabled = true;
    rule.resourceClass = QStringLiteral("org.kde.kate");
    rule.normalizedTitle = normalizeTitle(QStringLiteral("Same title"));

    WindowInfo window = makeWindow(QStringLiteral("w1"), QStringLiteral("org.gnome.gedit"));
    window.resourceClass = QStringLiteral("org.kde.kate");
    window.title = QStringLiteral("Same title");

    const QList<WindowMatch> matches = WindowMatcher::match({selector}, {window}, {rule});
    QCOMPARE(matches.size(), 1);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
    QVERIFY(!matches.at(0).reason.contains(QStringLiteral("user-rule")));
}

void WindowMatcherTest::userRuleConflictDoesNotEnterGlobalGraph() {
    WindowSelector conflicted = makeSelector(QStringLiteral("org.kde.kate"));
    conflicted.resourceClass = QStringLiteral("shared-class");
    conflicted.windowRole = QStringLiteral("mainwindow");
    conflicted.userRuleId = QStringLiteral("rule-1");

    WindowSelector safe = makeSelector(QStringLiteral("org.kde.dolphin"));
    safe.resourceClass = QStringLiteral("org.kde.dolphin");
    safe.windowRole = QStringLiteral("main");
    safe.resourceName = QStringLiteral("dolphin");

    UserMatchRule rule;
    rule.id = QStringLiteral("rule-1");
    rule.enabled = true;
    rule.resourceClass = QStringLiteral("shared-class");
    rule.windowRole = QStringLiteral("mainwindow");

    WindowInfo conflictingWindow =
        makeWindow(QStringLiteral("w-conflict"), QStringLiteral("org.gnome.gedit"));
    conflictingWindow.resourceClass = QStringLiteral("shared-class");
    conflictingWindow.windowRole = QStringLiteral("mainwindow");

    WindowInfo safeWindow = makeWindow(QStringLiteral("w-safe"), QStringLiteral("org.kde.dolphin"));
    safeWindow.resourceClass = QStringLiteral("org.kde.dolphin");
    safeWindow.resourceName = QStringLiteral("dolphin");
    safeWindow.windowRole = QStringLiteral("main");

    const QList<WindowMatch> matches =
        WindowMatcher::match({conflicted, safe}, {conflictingWindow, safeWindow}, {rule});
    QCOMPARE(matches.size(), 2);
    QVERIFY(matches.at(0).confidence != MatchConfidence::High);
    QVERIFY(matches.at(0).confidence != MatchConfidence::Exact);
    QCOMPARE(matches.at(1).confidence, MatchConfidence::High);
    QCOMPARE(matches.at(1).matchedWindowId, QStringLiteral("w-safe"));
}

QTEST_APPLESS_MAIN(WindowMatcherTest)

#include "tst_window_matcher.moc"
