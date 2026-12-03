#include "application/layout_compatibility.h"
#include "domain/display_snapshot.h"
#include "domain/layout_profile.h"
#include "domain/ports/window_manager_backend.h"

#include <QtTest>
#include <cmath>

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

DisplayInfo hdmiDisplay() {
    return DisplayInfo{.name = QStringLiteral("HDMI-1"),
                       .serialNumber = QStringLiteral("serial-2"),
                       .width = 2560,
                       .height = 1440,
                       .scale = 1.0,
                       .desktopCount = 4};
}

DisplayInfo dpDisplay() {
    return DisplayInfo{.name = QStringLiteral("DP-1"),
                       .serialNumber = QStringLiteral("serial-3"),
                       .width = 1920,
                       .height = 1080,
                       .scale = 1.0,
                       .desktopCount = 4};
}

DisplaySnapshot snapshotFromInfo(const DisplayInfo& info, int originX = 0, int originY = 0,
                                 bool hasOrigin = false) {
    DisplaySnapshot snapshot;
    snapshot.name = info.name;
    snapshot.serialNumber = info.serialNumber;
    snapshot.width = info.width;
    snapshot.height = info.height;
    snapshot.scalePercent = static_cast<int>(std::lround(info.scale * 100.0));
    snapshot.logicalOriginX = originX;
    snapshot.logicalOriginY = originY;
    snapshot.hasLogicalOrigin = hasOrigin;
    return snapshot;
}

WindowRule ruleFor(const QString& windowId, const QString& outputName, const QString& serial,
                   int desktop = 1) {
    WindowRule rule;
    rule.windowId = windowId;
    rule.width = 800;
    rule.height = 600;
    rule.desktop = desktop;
    rule.screen = 0;
    rule.selector.desktopFileName = QStringLiteral("org.kde.dolphin.desktop");
    rule.selector.resourceClass = QStringLiteral("dolphin");
    rule.selector.outputName = outputName;
    rule.selector.outputSerial = serial;
    return rule;
}

LayoutProfile multiProfile(const QList<DisplayInfo>& infos) {
    LayoutProfile profile;
    profile.id = QStringLiteral("p-multi");
    profile.workspaceId = QStringLiteral("ws");
    profile.name = QStringLiteral("Multi");
    profile.isDefault = true;
    for (int i = 0; i < infos.size(); ++i) {
        const DisplayInfo& info = infos.at(i);
        profile.displays.append(snapshotFromInfo(info, i * 1920, 0, true));
        profile.rules.append(
            ruleFor(QStringLiteral("{w-%1}").arg(i), info.name, info.serialNumber));
    }
    // keep scalar fields coherent for legacy consumers, not authoritative
    if (!infos.isEmpty()) {
        profile.outputKey = infos.first().name;
        profile.outputSerial = infos.first().serialNumber;
        profile.width = infos.first().width;
        profile.height = infos.first().height;
        profile.scalePercent = static_cast<int>(std::lround(infos.first().scale * 100.0));
    }
    return profile;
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
    void legacyScalarProfileNormalizesForCompatibility();
    void profileWithoutIdentityIsUnknown();
    void scalePercentUsesRoundedRatio();
    void incompatibleProfileNeverSucceeds();
    void ruleWithMissingMonitorIsExplicit();
    void profileWithoutRulesIsNeverCompatible();
    void profileDisplaysStoreMultipleSnapshots();
    void legacyScalarProfileNormalizesToSingleSnapshot();
    void compatibleWithMultipleMonitors();
    void differentOrderIsCompatible();
    void differentOriginIsCompatible();
    void savedSerialMissingIsMissingOutputWithoutNameFallback();
    void duplicateSerialIsAmbiguous();
    void nameWithoutSerialMatchesByName();
    void extraOutputIsIncompatible();
    void missingOutputInTopologyIsIncompatible();
    void perMonitorResolutionAndScaleMismatch();
    void ruleWithoutOutputIsExplicit();
    void invalidTopologyIsExplicit();
    void monitorWithoutWindowsIsNotInvalid();
    void duplicateProfileIdentityIsIncompatible();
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
    QVERIFY2(result.issues.first().message.contains(QStringLiteral("1920")),
             qPrintable(result.issues.first().message));

    display = laptopDisplay();
    display.scale = 2.0;
    const LayoutCompatibilityResult scaleResult =
        LayoutCompatibility::check(laptopProfile(), {display}, 2);
    QVERIFY(!scaleResult.compatible);
    QVERIFY(scaleResult.hasReason(CompatibilityReason::ScaleMismatch));
    QVERIFY2(scaleResult.issues.first().message.contains(QStringLiteral("125")),
             qPrintable(scaleResult.issues.first().message));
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

void LayoutCompatibilityTest::legacyScalarProfileNormalizesForCompatibility() {
    LayoutProfile profile = laptopProfile();
    profile.displays.clear(); // força normalização escalar

    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 2);
    QVERIFY(result.compatible);
    QVERIFY(result.issues.isEmpty());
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

void LayoutCompatibilityTest::compatibleWithMultipleMonitors() {
    const QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay(), dpDisplay()};
    const LayoutProfile profile = multiProfile(infos);
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY2(result.compatible,
             qPrintable(result.issues.isEmpty() ? QString() : result.issues.first().message));
    QVERIFY(result.issues.isEmpty());
}

void LayoutCompatibilityTest::differentOrderIsCompatible() {
    const QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay(), dpDisplay()};
    const LayoutProfile profile = multiProfile(infos);
    const QList<DisplayInfo> reordered = {dpDisplay(), laptopDisplay(), hdmiDisplay()};
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, reordered, 4);
    QVERIFY(result.compatible);
}

void LayoutCompatibilityTest::differentOriginIsCompatible() {
    QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    LayoutProfile profile = multiProfile(infos);
    // Same identity/res/scale, different logical origins in inventory.
    infos[0].logicalOriginX = 500;
    infos[0].logicalOriginY = 100;
    infos[0].hasLogicalOrigin = true;
    infos[1].logicalOriginX = 2420;
    infos[1].logicalOriginY = 100;
    infos[1].hasLogicalOrigin = true;
    profile.displays[0].logicalOriginX = 0;
    profile.displays[0].logicalOriginY = 0;
    profile.displays[1].logicalOriginX = 9999;
    profile.displays[1].logicalOriginY = 0;
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY2(result.compatible,
             qPrintable(result.issues.isEmpty() ? QString() : result.issues.first().message));
}

void LayoutCompatibilityTest::savedSerialMissingIsMissingOutputWithoutNameFallback() {
    QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    LayoutProfile profile = multiProfile(infos);
    // Remove serial from inventory but keep same name - must NOT fallback to name.
    infos[0].serialNumber = QStringLiteral("other-serial");
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::MissingOutput));
}

void LayoutCompatibilityTest::duplicateSerialIsAmbiguous() {
    QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    infos[1].serialNumber = infos[0].serialNumber; // duplicate serial in inventory
    LayoutProfile profile = multiProfile({laptopDisplay(), hdmiDisplay()});
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::AmbiguousOutput) ||
            result.hasReason(CompatibilityReason::DuplicateIdentity));
}

void LayoutCompatibilityTest::nameWithoutSerialMatchesByName() {
    DisplayInfo info = laptopDisplay();
    info.serialNumber.clear();
    LayoutProfile profile = multiProfile({info});
    profile.displays[0].serialNumber.clear();
    profile.rules[0].selector.outputSerial.clear();

    DisplayInfo actual = laptopDisplay();
    actual.serialNumber = QStringLiteral("changed-serial");
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, {actual}, 4);
    QVERIFY2(result.compatible,
             qPrintable(result.issues.isEmpty() ? QString() : result.issues.first().message));
}

void LayoutCompatibilityTest::extraOutputIsIncompatible() {
    const QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    const LayoutProfile profile = multiProfile({laptopDisplay()});
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::ExtraOutput));
}

void LayoutCompatibilityTest::missingOutputInTopologyIsIncompatible() {
    const QList<DisplayInfo> infos = {laptopDisplay()};
    const LayoutProfile profile = multiProfile({laptopDisplay(), hdmiDisplay()});
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::MissingOutput));
}

void LayoutCompatibilityTest::perMonitorResolutionAndScaleMismatch() {
    QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    LayoutProfile profile = multiProfile(infos);
    infos[1].width = 1280;
    infos[1].height = 720;
    LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::ResolutionMismatch));
    QVERIFY2(result.issues.first().message.contains(QStringLiteral("HDMI-1")),
             qPrintable(result.issues.first().message));

    infos = {laptopDisplay(), hdmiDisplay()};
    infos[1].scale = 1.5;
    result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::ScaleMismatch));
    QVERIFY2(result.issues.first().message.contains(QStringLiteral("HDMI-1")),
             qPrintable(result.issues.first().message));
}

void LayoutCompatibilityTest::ruleWithoutOutputIsExplicit() {
    LayoutProfile profile = multiProfile({laptopDisplay()});
    profile.rules.first().selector.outputName.clear();
    profile.rules.first().selector.outputSerial.clear();
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay()}, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::RuleWithoutOutput));
}

void LayoutCompatibilityTest::invalidTopologyIsExplicit() {
    LayoutProfile profile = multiProfile({laptopDisplay(), hdmiDisplay()});
    profile.displays[1].width = 0; // incomplete topology
    const LayoutCompatibilityResult result =
        LayoutCompatibility::check(profile, {laptopDisplay(), hdmiDisplay()}, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::InvalidTopology));
}

void LayoutCompatibilityTest::monitorWithoutWindowsIsNotInvalid() {
    // 2 monitors in topology, only 1 rule targeting first monitor - second has no rules/windows.
    QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    LayoutProfile profile = multiProfile(infos);
    profile.rules.removeLast(); // remove rule for hdmi
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY2(result.compatible,
             qPrintable(result.issues.isEmpty() ? QString() : result.issues.first().message));
}

void LayoutCompatibilityTest::duplicateProfileIdentityIsIncompatible() {
    QList<DisplayInfo> infos = {laptopDisplay(), hdmiDisplay()};
    LayoutProfile profile = multiProfile(infos);
    profile.displays[1].serialNumber = profile.displays[0].serialNumber; // duplicate in profile
    const LayoutCompatibilityResult result = LayoutCompatibility::check(profile, infos, 4);
    QVERIFY(!result.compatible);
    QVERIFY(result.hasReason(CompatibilityReason::DuplicateIdentity) ||
            result.hasReason(CompatibilityReason::AmbiguousOutput));
}

QTEST_MAIN(LayoutCompatibilityTest)

#include "tst_layout_compatibility.moc"
