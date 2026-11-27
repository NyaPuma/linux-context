#pragma once

#include "application/window_matcher.h"
#include "domain/ports/window_manager_backend.h"
#include "domain/window_identity.h"

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

class QTimer;

// Espera limitada por janelas esperadas, sem bloquear a thread da interface.
class WindowStartupTracker final : public QObject {
    Q_OBJECT

  public:
    explicit WindowStartupTracker(WindowManagerBackend* backend, QObject* parent = nullptr);

    void start(const QList<WindowSelector>& selectors, int timeoutMs = 20000,
               const QList<UserMatchRule>& userRules = {});
    void cancel();

  Q_SIGNALS:
    void progress(int matched, int total);
    void finished(bool success, QString message, QList<WindowMatch> matches);

  private:
    void evaluate();
    void finish(bool success, const QString& message, const QList<WindowMatch>& matches);
    void onWindowEvent(const WindowInfo& info, bool added);

    WindowManagerBackend* m_backend = nullptr;
    QList<WindowSelector> m_selectors;
    QList<UserMatchRule> m_userRules;
    QList<WindowInfo> m_windows;
    QSet<QString> m_removedIds;
    QTimer* m_timeout = nullptr;
    int m_timeoutMs = 20000;
    int m_generation = 0;
    int m_lastProgress = -1;
    bool m_active = false;
};
