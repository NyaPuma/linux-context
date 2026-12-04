#pragma once

#include <QString>

// NFKC -> casefold -> trim -> collapse whitespace; text is not removed.
[[nodiscard]] inline QString normalizeTitle(const QString& title) {
    return title.normalized(QString::NormalizationForm_KC).toCaseFolded().simplified();
}

// Segment before " — " or " - " (whichever comes first); without a separator, the whole title.
[[nodiscard]] inline QString titleKeyFor(const QString& normalizedTitle) {
    const qsizetype emDash = normalizedTitle.indexOf(QStringLiteral(" — "));
    const qsizetype hyphen = normalizedTitle.indexOf(QStringLiteral(" - "));
    qsizetype cut = normalizedTitle.size();
    if (emDash >= 0) {
        cut = emDash;
    }
    if (hyphen >= 0 && hyphen < cut) {
        cut = hyphen;
    }
    return normalizedTitle.left(cut);
}

struct WindowSelector final {
    QString desktopFileName;
    QString resourceClass;
    QString resourceName;
    QString windowRole;
    QString normalizedTitle;
    QString titleKey;
    QString outputName;
    QString outputSerial;
    QString legacyWindowId;
    QString userRuleId; // links the rule to a UserMatchRule: the matcher produces user-rule:<id>.
    bool normalWindow = true;
    bool transient = false;
    int ordinal = -1;
};

enum class MatchConfidence { None, Weak, Probable, High, Exact };

struct WindowMatch final {
    int ruleIndex = -1;
    int windowIndex = -1;
    QString matchedWindowId; // session identity, assigned after matching.
    MatchConfidence confidence = MatchConfidence::None;
    QString reason;
};
