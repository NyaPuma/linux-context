#include "domain/ports/window_manager_backend.h"
#include "domain/window_identity.h"

#include <QtTest>

namespace {

bool hasPersistentIdentity(const WindowSelector& selector) {
    return !selector.desktopFileName.isEmpty() || !selector.resourceClass.isEmpty() ||
           !selector.resourceName.isEmpty() || !selector.windowRole.isEmpty() ||
           !selector.normalizedTitle.isEmpty();
}

} // namespace

class WindowIdentityTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void normalizeTitleNfkcCasefoldTrimAndCollapse();
    void titleKeyUsesEmDashOrPlainHyphen();
    void selectorWithoutLegacyIdIsStillUsable();
    void matchDefaultsAreSafe();
    void windowInfoNewFieldsHaveSafeDefaults();
};

void WindowIdentityTest::normalizeTitleNfkcCasefoldTrimAndCollapse() {
    // NFKC expands fullwidth forms and the FI ligature; Qt's casefold lowercases (simple folding).
    QCOMPARE(normalizeTitle(QStringLiteral("  ＦＩＬＥ\u00A0 Straße\t —   Editor  ")),
             QStringLiteral("file straße — editor"));
    QCOMPARE(normalizeTitle(QStringLiteral("ÄÖÜ")), QStringLiteral("äöü"));
    QCOMPARE(normalizeTitle(QStringLiteral("A\n\t B")), QStringLiteral("a b"));
    QCOMPARE(normalizeTitle(QStringLiteral("Kate — file.txt")), QStringLiteral("kate — file.txt"));
    QCOMPARE(normalizeTitle(QString()), QString());
    QCOMPARE(normalizeTitle(QStringLiteral("   ")), QString());
}

void WindowIdentityTest::titleKeyUsesEmDashOrPlainHyphen() {
    QCOMPARE(titleKeyFor(normalizeTitle(QStringLiteral("Untitled — Kate"))),
             QStringLiteral("untitled"));
    QCOMPARE(titleKeyFor(normalizeTitle(QStringLiteral("Untitled - Kate"))),
             QStringLiteral("untitled"));
    QCOMPARE(titleKeyFor(normalizeTitle(QStringLiteral("A - B — C"))), QStringLiteral("a"));
    QCOMPARE(titleKeyFor(normalizeTitle(QStringLiteral("Notes"))), QStringLiteral("notes"));
}

void WindowIdentityTest::selectorWithoutLegacyIdIsStillUsable() {
    WindowSelector selector;
    selector.desktopFileName = QStringLiteral("org.kde.kate");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));
    selector.titleKey = titleKeyFor(selector.normalizedTitle);

    QVERIFY(selector.legacyWindowId.isEmpty());
    QVERIFY(hasPersistentIdentity(selector));
    QCOMPARE(selector.titleKey, QStringLiteral("untitled"));
    QVERIFY(selector.normalWindow);
    QVERIFY(!selector.transient);
    QCOMPARE(selector.ordinal, -1);
    QVERIFY(selector.userRuleId.isEmpty());
}

void WindowIdentityTest::matchDefaultsAreSafe() {
    WindowMatch match;
    QCOMPARE(match.ruleIndex, -1);
    QCOMPARE(match.windowIndex, -1);
    QVERIFY(match.matchedWindowId.isEmpty());
    QCOMPARE(match.confidence, MatchConfidence::None);
    QVERIFY(match.reason.isEmpty());

    QVERIFY(MatchConfidence::None < MatchConfidence::Weak);
    QVERIFY(MatchConfidence::Weak < MatchConfidence::Probable);
    QVERIFY(MatchConfidence::Probable < MatchConfidence::High);
    QVERIFY(MatchConfidence::High < MatchConfidence::Exact);
}

void WindowIdentityTest::windowInfoNewFieldsHaveSafeDefaults() {
    WindowInfo info;
    QVERIFY(info.desktopFileName.isEmpty());
    QVERIFY(info.resourceClass.isEmpty());
    QVERIFY(info.resourceName.isEmpty());
    QVERIFY(info.windowRole.isEmpty());
    QVERIFY(info.outputName.isEmpty());
    QVERIFY(info.outputSerial.isEmpty());
    QVERIFY(info.normalWindow);
    QVERIFY(!info.transient);
    QCOMPARE(info.pid, -1);
    QCOMPARE(info.desktop, -1);
    QCOMPARE(info.screen, -1);

    info.desktopFileName = QStringLiteral("org.kde.kate");
    info.resourceClass = QStringLiteral("kate");
    info.resourceName = QStringLiteral("kate");
    info.windowRole = QStringLiteral("mainwindow");
    info.outputName = QStringLiteral("eDP-1");
    info.outputSerial = QStringLiteral("serial-1");
    info.normalWindow = false;
    info.transient = true;
    info.pid = 1234;

    QCOMPARE(info.desktopFileName, QStringLiteral("org.kde.kate"));
    QCOMPARE(info.resourceClass, QStringLiteral("kate"));
    QCOMPARE(info.resourceName, QStringLiteral("kate"));
    QCOMPARE(info.windowRole, QStringLiteral("mainwindow"));
    QCOMPARE(info.outputName, QStringLiteral("eDP-1"));
    QCOMPARE(info.outputSerial, QStringLiteral("serial-1"));
    QVERIFY(!info.normalWindow);
    QVERIFY(info.transient);
    QCOMPARE(info.pid, 1234);
}

QTEST_APPLESS_MAIN(WindowIdentityTest)

#include "tst_window_identity.moc"
