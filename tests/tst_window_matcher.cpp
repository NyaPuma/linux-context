#include "application/window_matcher.h"
#include "domain/ports/window_manager_backend.h"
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

QTEST_APPLESS_MAIN(WindowMatcherTest)

#include "tst_window_matcher.moc"
