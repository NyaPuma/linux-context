#pragma once

#include "domain/layout_profile.h"
#include "domain/ports/application_launcher.h"
#include "domain/ports/window_manager_backend.h"
#include "domain/user_match_rule.h"
#include "infrastructure/desktop_environment.h"
#include "infrastructure/workspace_repository.h"

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantList>
#include <functional>

class WindowStartupTracker;

class ActivationService final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList previewList READ previewList NOTIFY previewListChanged)
    Q_PROPERTY(QStringList resultList READ resultList NOTIFY resultListChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString previewStatus READ previewStatus NOTIFY previewStatusChanged)
    Q_PROPERTY(QString backendId READ backendId NOTIFY backendStatusChanged)
    Q_PROPERTY(QString compositor READ compositor NOTIFY backendStatusChanged)
    Q_PROPERTY(QString backendStatus READ backendStatus NOTIFY backendStatusChanged)
    Q_PROPERTY(QString backendMessage READ backendMessage NOTIFY backendStatusChanged)
    Q_PROPERTY(
        QVariantList backendCapabilities READ backendCapabilities NOTIFY backendStatusChanged)
    Q_PROPERTY(QString layoutStatus READ layoutStatus NOTIFY layoutStatusChanged)
    Q_PROPERTY(QString layoutProgress READ layoutProgress NOTIFY layoutProgressChanged)
    Q_PROPERTY(QVariantMap profileCompatibilities READ profileCompatibilities NOTIFY
                   profileCompatibilitiesChanged)
    Q_PROPERTY(QString profileCompatibilityError READ profileCompatibilityError NOTIFY
                   profileCompatibilitiesChanged)

  public:
    explicit ActivationService(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                               WindowManagerBackend* backend = nullptr, QObject* parent = nullptr);

    [[nodiscard]] QStringList preview(const QString& workspaceId) const;
    void activate(const QString& workspaceId, std::function<void(LaunchResult, int)> callback);

    [[nodiscard]] QStringList previewList() const;
    [[nodiscard]] QStringList resultList() const;
    [[nodiscard]] bool active() const;
    [[nodiscard]] QString previewStatus() const;
    [[nodiscard]] QString backendId() const;
    [[nodiscard]] QString compositor() const;
    [[nodiscard]] QString backendStatus() const;
    [[nodiscard]] QString backendMessage() const;
    [[nodiscard]] QVariantList backendCapabilities() const;
    [[nodiscard]] QString layoutStatus() const;
    [[nodiscard]] QString layoutProgress() const;
    [[nodiscard]] QVariantMap profileCompatibilities() const;
    [[nodiscard]] QString profileCompatibilityError() const;

    // Deliberate test seam: shortens the wait in tests without changing the production value (20
    // s).
    void setRestoreTimeoutMs(int timeoutMs);

    Q_INVOKABLE void showPreview(const QString& workspaceId);
    Q_INVOKABLE void activateWorkspace(const QString& workspaceId);
    Q_INVOKABLE void cancelActivation();
    Q_INVOKABLE void refreshBackendStatus();
    Q_INVOKABLE void captureWorkspaceLayout(const QString& workspaceId);
    Q_INVOKABLE void restoreWorkspaceLayout(const QString& workspaceId);
    Q_INVOKABLE void restoreWorkspaceLayoutForProfile(const QString& workspaceId,
                                                      const QString& profileId);
    Q_INVOKABLE void refreshProfileCompatibilities(const QString& workspaceId);
    void setCompositor(Compositor compositor);

  Q_SIGNALS:
    void previewListChanged();
    void previewStatusChanged();
    void resultListChanged();
    void activeChanged();
    void backendStatusChanged();
    void layoutStatusChanged();
    void layoutProgressChanged();
    void profileCompatibilitiesChanged();

  private:
    [[nodiscard]] QStringList previewLines(const QString& workspaceId, bool* error) const;
    [[nodiscard]] static LaunchResult openTarget(const LaunchEntry& entry);
    [[nodiscard]] QString layoutBackendError(Capability capability) const;
    void setLayoutStatus(const QString& status);
    void appendLayoutStatus(const QString& text);
    void setLayoutProgress(const QString& progress);
    void stopRestoreTracking(bool reportCancellation);
    void restoreLayoutForWorkspace(const QString& workspaceId, bool appendResult);
    void restoreProfileWorkspace(const QString& workspaceId, const QString& profileId,
                                 bool appendResult);
    void applyLayoutRestore(const WindowLayout& layout, const QList<UserMatchRule>& userRules,
                            quint64 requestId, const std::function<void(const QString&)>& report);
    void applyRestoredLayout(const WindowLayout& layout, quint64 requestId,
                             const std::function<void(const QString&)>& report);
    void finishCapture(const QString& workspaceId, const QList<DisplayInfo>& initialDisplays,
                       const QList<WindowInfo>& capturedWindows, const QString& backendStatus);
    void handleResult(int index, const LaunchResult& result);
    void activateNext();
    void setActive(bool value);
    void setBackendState(const QString& status, const QString& message,
                         const QVariantList& capabilities);

    WorkspaceRepository* m_repository = nullptr;
    ApplicationLauncher* m_launcher = nullptr;
    WindowManagerBackend* m_backend = nullptr;
    WindowStartupTracker* m_restoreTracker = nullptr;
    QList<LaunchEntry> m_entries;
    QStringList m_previewList;
    QStringList m_resultList;
    QString m_previewStatus = QStringLiteral("empty");
    QString m_layoutStatus;
    QString m_layoutProgress;
    QString m_currentWorkspaceId;
    QString m_backendId;
    Compositor m_compositor = Compositor::Unknown;
    QString m_backendStatus = QStringLiteral("checking");
    QString m_backendMessage;
    QVariantList m_backendCapabilities;
    QVariantMap m_profileCompatibilities;
    QString m_profileCompatibilityError;
    QString m_profileCompatibilityWorkspaceId;
    quint64 m_profileCompatibilityRequest = 0;
    QString m_layoutWorkspaceId;
    quint64 m_layoutRequest = 0;
    std::function<void(LaunchResult, int)> m_callback;
    int m_index = 0;
    int m_restoreTimeoutMs = 20000;
    bool m_active = false;
    bool m_cancelled = false;
    bool m_restorePending = false;
};
