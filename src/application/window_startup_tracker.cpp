#include "window_startup_tracker.h"

#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <algorithm>

namespace {

[[nodiscard]] bool strongEnough(MatchConfidence confidence) {
    return confidence == MatchConfidence::High || confidence == MatchConfidence::Exact;
}

void upsertWindow(QList<WindowInfo>& windows, const WindowInfo& info) {
    for (qsizetype i = 0; i < windows.size(); ++i) {
        if (windows.at(i).id == info.id) {
            windows.replace(i, info);
            return;
        }
    }
    windows.append(info);
}

[[nodiscard]] QString selectorLabel(const WindowSelector& selector, int index) {
    // The previous session ID is the least useful hint after the application relaunches.
    QString leaf = selector.normalizedTitle;
    if (leaf.isEmpty()) {
        leaf = selector.windowRole;
    }
    if (leaf.isEmpty()) {
        leaf = selector.desktopFileName;
    }
    if (leaf.isEmpty()) {
        leaf = selector.resourceClass;
    }
    if (leaf.isEmpty()) {
        leaf = selector.legacyWindowId;
    }
    if (leaf.isEmpty()) {
        leaf = QString::number(index);
    }
    const QString appIdentity =
        !selector.desktopFileName.isEmpty() ? selector.desktopFileName : selector.resourceClass;
    if (appIdentity.isEmpty() || appIdentity == leaf) {
        return leaf;
    }
    return QStringLiteral("%1 (%2)").arg(appIdentity, leaf);
}

} // namespace

WindowStartupTracker::WindowStartupTracker(WindowManagerBackend* backend, QObject* parent)
    : QObject(parent), m_backend(backend), m_timeout(new QTimer(this)) {
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        if (!m_active) {
            return;
        }
        const QList<WindowMatch> matches =
            WindowMatcher::match(m_selectors, m_windows, m_userRules);
        QStringList missing;
        for (const WindowMatch& match : matches) {
            if (!strongEnough(match.confidence)) {
                missing.append(selectorLabel(m_selectors.at(match.ruleIndex), match.ruleIndex));
            }
        }
        finish(false,
               QStringLiteral("timed out (%1 ms): missing windows: %2")
                   .arg(m_timeoutMs)
                   .arg(missing.join(QStringLiteral(", "))),
               matches);
    });
}

void WindowStartupTracker::start(const QList<WindowSelector>& selectors, int timeoutMs,
                                 const QList<UserMatchRule>& userRules) {
    if (m_active) {
        cancel();
    }
    m_selectors = selectors;
    m_userRules = userRules;
    m_windows.clear();
    m_removedIds.clear();
    m_lastProgress = -1;
    m_timeoutMs = std::max(1, timeoutMs);
    m_active = true;
    ++m_generation;
    const int generation = m_generation;
    m_timeout->start(m_timeoutMs);

    if (m_backend == nullptr) {
        finish(false, QStringLiteral("window backend unavailable"), {});
        return;
    }
    QPointer<WindowStartupTracker> guard(this);
    m_backend->subscribeWindowEvents([guard, this, generation](const WindowInfo& info, bool added) {
        if (!guard || !m_active || generation != m_generation) {
            return;
        }
        onWindowEvent(info, added);
    });
    m_backend->listWindows([guard, this, generation](const BackendResult& result) {
        if (!guard || !m_active || generation != m_generation) {
            return;
        }
        if (result.status != CapabilityStatus::Supported) {
            finish(false,
                   QStringLiteral("failed to list windows: %1")
                       .arg(result.message.isEmpty() ? QStringLiteral("no backend detail")
                                                     : result.message),
                   {});
            return;
        }
        // The snapshot may be older than events already received: events win over the snapshot.
        for (const WindowInfo& info : result.windows) {
            if (!m_removedIds.contains(info.id)) {
                upsertWindow(m_windows, info);
            }
        }
        m_removedIds.clear();
        evaluate();
    });
}

void WindowStartupTracker::cancel() {
    if (!m_active) {
        return;
    }
    finish(false, QStringLiteral("cancelled"), {});
}

void WindowStartupTracker::evaluate() {
    if (!m_active) {
        return;
    }
    const QList<WindowMatch> matches = WindowMatcher::match(m_selectors, m_windows, m_userRules);
    int matched = 0;
    for (const WindowMatch& match : matches) {
        if (strongEnough(match.confidence)) {
            ++matched;
        }
    }
    if (matched > m_lastProgress) {
        m_lastProgress = matched;
        Q_EMIT progress(matched, static_cast<int>(m_selectors.size()));
    }
    if (matched == m_selectors.size()) {
        finish(true, QStringLiteral("windows found"), matches);
    }
}

void WindowStartupTracker::finish(bool success, const QString& message,
                                  const QList<WindowMatch>& matches) {
    if (!m_active) {
        return;
    }
    m_active = false;
    m_timeout->stop();
    ++m_generation;
    Q_EMIT finished(success, message, matches);
}

void WindowStartupTracker::onWindowEvent(const WindowInfo& info, bool added) {
    if (!m_active || info.id.isEmpty()) {
        return;
    }
    qsizetype index = -1;
    for (qsizetype i = 0; i < m_windows.size(); ++i) {
        if (m_windows.at(i).id == info.id) {
            index = i;
            break;
        }
    }
    if (added) {
        m_removedIds.remove(info.id);
        upsertWindow(m_windows, info);
    } else {
        m_removedIds.insert(info.id);
        if (index >= 0) {
            m_windows.removeAt(index);
        }
    }
    evaluate();
}
