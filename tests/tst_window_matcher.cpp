#include "application/window_matcher.h"
#include "domain/ports/window_manager_backend.h"
#include "domain/window_identity.h"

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

QTEST_APPLESS_MAIN(WindowMatcherTest)

#include "tst_window_matcher.moc"
