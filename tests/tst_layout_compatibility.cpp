#include "application/layout_compatibility.h"
#include "domain/display_snapshot.h"
#include "domain/layout_profile.h"
#include "domain/ports/window_manager_backend.h"

#include <QtTest>

namespace {

DisplayInfo laptopDisplay() {
    return DisplayInfo{.name = QStringLiteral("eDP-1"),
                       .serialNumber = QStringLiteral("serial-1"),
                       .width = 1920,
                       .height = 1080,
                       .scale = 1.25,
                       .desktopCount = 2};
}

WindowRule appRule() {
    WindowRule rule;
    rule.windowId = QStringLiteral("{window-1}");
    rule.width = 800;
    rule.height = 600;
    rule.desktop = 1;
    rule.screen = 0;
    rule.selector.desktopFileName = QStringLiteral("org.kde.dolphin.desktop");
    rule.selector.resourceClass = QStringLiteral("dolphin");
    rule.selector.outputName = QStringLiteral("eDP-1");
    rule.selector.outputSerial = QStringLiteral("serial-1");
    return rule;
}

LayoutProfile laptopProfile() {
    return LayoutProfile{.id = QStringLiteral("profile-1"),
                         .workspaceId = QStringLiteral("workspace-1"),
                         .name = QStringLiteral("Portátil"),
                         .outputKey = QStringLiteral("eDP-1"),
                         .outputSerial = QStringLiteral("serial-1"),
                         .width = 1920,
                         .height = 1080,
                         .scalePercent = 125,
                         .isDefault = true,
                         .rules = {appRule()},
                         .displays = {}};
}

} // namespace

class LayoutCompatibilityTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void compatibleProfileIsAccepted();
    void missingOutputIsExplicit();
    void resolutionMismatchIsExplicit();
    void desktopOutOfRangeIsExplicit();
    void rulesWithoutApplicationAreExplicit();
    void emptyInventoryIsUnknown();
    void serialEmptyUsesName();
    void legacyIndexIsLastResort();
    void profileWithoutIdentityIsUnknown();
    void scalePercentUsesRoundedRatio();
    void incompatibleProfileNeverSucceeds();
    void ruleWithMissingMonitorIsExplicit();
    void profileWithoutRulesIsNeverCompatible();
    void profileDisplaysStoreMultipleSnapshots();
    void legacyScalarProfileNormalizesToSingleSnapshot();
};
void LayoutCompatibilityTest::compatibleProfileIsAccepted() {
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(laptopProfile(), {laptopDisplay()}, 2);
    QVERIFY(result.compatible);
    QVERIFY(result.issues.isEmpty());
}

void LayoutCompatibilityTest::missingOutputIsExplicit() {
    DisplayInfo other = laptopDisplay();
    other.serialNumber = QStringLiteral("serial-2");
    other.name = QStringLiteral("HDMI-1");

    // Serial identity is authoritative: a display with a matching name is not a match.
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(laptopProfile(), {other}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::MissingOutput));
    QVERIFY2(result.issues.first().message.contains(QStringLiteral("serial-1")),
             qPrintable(result.issues.first().message));

    LayoutProfile profile = laptopProfile();
    profile.outputSerial.clear();
    profile.outputKey = QStringLiteral("DP-9");
    QVERIFY(!LayoutCompatibility::check(profile, {laptopDisplay()}, 2).compatible);
    QVERIFY(LayoutCompatibility::check(profile, {laptopDisplay()}, 2)
                .hasReason(CompatibilityReason::MissingOutput));
}

void LayoutCompatibilityTest::resolutionMismatchIsExplicit() {
    DisplayInfo display = laptopDisplay();
    display.width = 1366;
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(laptopProfile(), {display}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::ResolutionMismatch));

    display = laptopDisplay();
    display.scale = 2.0;
    QVERIFY(!LayoutCompatibility::check(laptopProfile(), {display}, 2).compatible);
    QVERIFY(LayoutCompatibility::check(laptopProfile(), {display}, 2)
                .hasReason(CompatibilityReason::ResolutionMismatch));
}

void LayoutCompatibilityTest::desktopOutOfRangeIsExplicit() {
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(laptopProfile(), {laptopDisplay()}, 1);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::DesktopOutOfRange));
    QVERIFY2(result.issues.first().message.contains(QStringLiteral("1")),
             qPrintable(result.issues.first().message));

    // The explicit desktopCount argument is authoritative, not the inventory copy.
    QVERIFY(LayoutCompatibility::check(laptopProfile(), {laptopDisplay()}, 2).compatible);
}

void LayoutCompatibilityTest::rulesWithoutApplicationAreExplicit() {
    LayoutProfile profile = laptopProfile();
    profile.rules.first().selector.desktopFileName.clear();
    profile.rules.first().selector.resourceClass.clear();

    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::RulesWithoutApplication));
}

void LayoutCompatibilityTest::emptyInventoryIsUnknown() {
    // A stale KWin script answers "unsupported" with no display list; never invent one.
    const LayoutCompatibilityResult result = LayoutCompatibility::check(laptopProfile(), {}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::Unknown));
}

void LayoutCompatibilityTest::serialEmptyUsesName() {
    LayoutProfile profile = laptopProfile();
    profile.outputSerial.clear();
    profile.rules.first().selector.outputSerial.clear();

    DisplayInfo display = laptopDisplay();
    display.serialNumber = QStringLiteral("other-serial");

    QVERIFY(LayoutCompatibility::check(profile, {display}, 2).compatible);
}

void LayoutCompatibilityTest::legacyIndexIsLastResort() {
    LayoutProfile profile = laptopProfile();
    profile.outputKey.clear();
    profile.outputSerial.clear();

    QCOMPARE(LayoutCompatibility::check(profile, {laptopDisplay()}, 2).compatible, true);

    WindowRule second = appRule();
    second.screen = 5;
    profile.rules.append(second);
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::MissingOutput));
}

void LayoutCompatibilityTest::profileWithoutIdentityIsUnknown() {
    LayoutProfile profile = laptopProfile();
    profile.outputKey.clear();
    profile.outputSerial.clear();
    for (WindowRule& rule : profile.rules) {
        rule.screen = -1;
    }

    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::Unknown));
}

void LayoutCompatibilityTest::scalePercentUsesRoundedRatio() {
    DisplayInfo display = laptopDisplay();
    display.scale = 1.0;
    LayoutProfile profile = laptopProfile();
    profile.scalePercent = 100;

    QVERIFY(LayoutCompatibility::check(profile, {display}, 2).compatible);

    display.scale = 1.26;
    QVERIFY(!LayoutCompatibility::check(profile, {display}, 2).compatible);

    profile.scalePercent = 126;
    display.scale = 1.257; // round(125.7) = 126
    QVERIFY(LayoutCompatibility::check(profile, {display}, 2).compatible);
}

void LayoutCompatibilityTest::incompatibleProfileNeverSucceeds() {
    DisplayInfo display = laptopDisplay();
    LayoutProfile profile = laptopProfile();

    QVERIFY(LayoutCompatibility::check(profile, {display}, 2).compatible);

    display.width = 1280;
    QVERIFY(!LayoutCompatibility::check(profile, {display}, 2).compatible);

    display = laptopDisplay();
    profile.rules.first().desktop = 9;
    QVERIFY(!LayoutCompatibility::check(profile, {display}, 2).compatible);

    profile = laptopProfile();
    profile.rules.first().selector.resourceClass.clear();
    profile.rules.first().selector.desktopFileName.clear();
    QVERIFY(!LayoutCompatibility::check(profile, {display}, 2).compatible);

    QVERIFY(!LayoutCompatibility::check(profile, {}, 2).compatible);
}

void LayoutCompatibilityTest::ruleWithMissingMonitorIsExplicit() {
    LayoutProfile profile = laptopProfile();
    profile.rules.first().selector.outputSerial = QStringLiteral("serial-ausente");
    profile.rules.first().selector.outputName = QStringLiteral("HDMI-9");

    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::MissingRuleOutput));
    QVERIFY2(result.issues.first().message.contains(QStringLiteral("serial-ausente")),
             qPrintable(result.issues.first().message));
}

void LayoutCompatibilityTest::profileWithoutRulesIsNeverCompatible() {
    LayoutProfile profile = laptopProfile();
    profile.rules.clear();

    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 2);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::NoRules));
}

void LayoutCompatibilityTest::profileDisplaysStoreMultipleSnapshots() {
    LayoutProfile profile = laptopProfile();
    DisplaySnapshot primary;
    primary.name = QStringLiteral("eDP-1");
    primary.serialNumber = QStringLiteral("serial-1");
    primary.width = 1920;
    primary.height = 1080;
    primary.scalePercent = 125;
    primary.logicalOriginX = 0;
    primary.logicalOriginY = 0;
    primary.hasLogicalOrigin = true;

    DisplaySnapshot secondary;
    secondary.name = QStringLiteral("HDMI-1");
    secondary.serialNumber = QStringLiteral("serial-2");
    secondary.width = 2560;
    secondary.height = 1440;
    secondary.scalePercent = 100;
    secondary.logicalOriginX = 1920;
    secondary.logicalOriginY = 0;
    secondary.hasLogicalOrigin = true;

    profile.displays = {primary, secondary};

    QCOMPARE(profile.displays.size(), 2);
    QCOMPARE(profile.displays.at(0).name, QStringLiteral("eDP-1"));
    QCOMPARE(profile.displays.at(1).serialNumber, QStringLiteral("serial-2"));
    QCOMPARE(profile.displays.at(1).logicalOriginX, 1920);
    QVERIFY(profile.displays.at(1).hasLogicalOrigin);
}

void LayoutCompatibilityTest::legacyScalarProfileNormalizesToSingleSnapshot() {
    LayoutProfile profile = laptopProfile();
    profile.displays.clear();

    const DisplaySnapshot snapshot = legacyDisplaySnapshot(profile);

    QCOMPARE(snapshot.name, profile.outputKey);
    QCOMPARE(snapshot.serialNumber, profile.outputSerial);
    QCOMPARE(snapshot.width, profile.width);
    QCOMPARE(snapshot.height, profile.height);
    QCOMPARE(snapshot.scalePercent, profile.scalePercent);
    QVERIFY(!snapshot.hasLogicalOrigin);
}

QTEST_MAIN(LayoutCompatibilityTest)

#include "tst_layout_compatibility.moc"
