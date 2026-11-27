#pragma once

#include <QString>

// NFKC -> casefold -> trim -> colapso de whitespace; o texto não é removido.
[[nodiscard]] inline QString normalizeTitle(const QString& title) {
    return title.normalized(QString::NormalizationForm_KC).toCaseFolded().simplified();
}

// Segmento antes de " — " ou " - " (o que aparecer primeiro); sem separador, o título inteiro.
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
    QString userRuleId; // liga a regra a uma UserMatchRule: o matcher produce user-rule:<id>.
    bool normalWindow = true;
    bool transient = false;
    int ordinal = -1;
};

enum class MatchConfidence { None, Weak, Probable, High, Exact };

struct WindowMatch final {
    int ruleIndex = -1;
    int windowIndex = -1;
    QString matchedWindowId; // identidade de sessão, atribuída após correspondência.
    MatchConfidence confidence = MatchConfidence::None;
    QString reason;
};
