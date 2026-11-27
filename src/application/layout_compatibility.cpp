#include "application/layout_compatibility.h"

#include <cmath>

namespace {

void addIssue(LayoutCompatibilityResult& result, CompatibilityReason reason,
              const QString& message) {
    result.issues.append({reason, message});
}

} // namespace

bool LayoutCompatibilityResult::hasReason(CompatibilityReason reason) const {
    for (const LayoutCompatibilityIssue& issue : issues) {
        if (issue.reason == reason) {
            return true;
        }
    }
    return false;
}

namespace LayoutCompatibility {

LayoutCompatibilityResult check(const LayoutProfile& profile, const QList<DisplayInfo>& displays,
                                int desktopCount) {
    LayoutCompatibilityResult result;

    // Sem inventário (script desactualizado, backend sem capacidade) nada pode ser afirmado.
    if (displays.isEmpty()) {
        addIssue(result, CompatibilityReason::Unknown,
                 QStringLiteral("inventário de ecrãs indisponível"));
        return result;
    }

    const DisplayInfo* matched = nullptr;
    if (!profile.outputSerial.isEmpty()) {
        for (const DisplayInfo& display : displays) {
            if (display.serialNumber == profile.outputSerial) {
                matched = &display;
                break;
            }
        }
        if (matched == nullptr) {
            addIssue(result, CompatibilityReason::MissingOutput,
                     QStringLiteral("saída com serial %1 ausente").arg(profile.outputSerial));
        }
    } else if (!profile.outputKey.isEmpty()) {
        for (const DisplayInfo& display : displays) {
            if (display.name == profile.outputKey) {
                matched = &display;
                break;
            }
        }
        if (matched == nullptr) {
            addIssue(result, CompatibilityReason::MissingOutput,
                     QStringLiteral("saída %1 ausente").arg(profile.outputKey));
        }
    } else {
        bool hasLegacyIndex = false;
        for (const WindowRule& rule : profile.rules) {
            if (rule.screen < 0) {
                continue;
            }
            hasLegacyIndex = true;
            if (rule.screen >= displays.size()) {
                addIssue(result, CompatibilityReason::MissingOutput,
                         QStringLiteral("índice de ecrã legado %1 ausente").arg(rule.screen));
            } else if (matched == nullptr) {
                matched = &displays.at(rule.screen);
            }
        }
        if (!hasLegacyIndex) {
            addIssue(result, CompatibilityReason::Unknown,
                     QStringLiteral("perfil sem identidade de saída"));
        }
    }

    if (matched != nullptr &&
        (matched->width != profile.width || matched->height != profile.height ||
         static_cast<int>(std::lround(matched->scale * 100.0)) != profile.scalePercent)) {
        addIssue(
            result, CompatibilityReason::ResolutionMismatch,
            QStringLiteral("resolução/escala da saída %1 diferentes do perfil").arg(matched->name));
    }

    for (const WindowRule& rule : profile.rules) {
        if (rule.desktop < -1 || rule.desktop >= desktopCount) {
            addIssue(result, CompatibilityReason::DesktopOutOfRange,
                     QStringLiteral("desktop %1 fora do intervalo (0..%2)")
                         .arg(rule.desktop)
                         .arg(qMax(0, desktopCount - 1)));
        }
        if (rule.selector.desktopFileName.isEmpty() && rule.selector.resourceClass.isEmpty()) {
            addIssue(result, CompatibilityReason::RulesWithoutApplication,
                     QStringLiteral("regra sem aplicação para %1").arg(rule.windowId));
        }
    }

    result.compatible = result.issues.isEmpty();
    return result;
}

} // namespace LayoutCompatibility
