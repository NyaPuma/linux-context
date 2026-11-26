#pragma once

#include "domain/ports/application_launcher.h"
#include "infrastructure/workspace_repository.h"

#include <QObject>
#include <QStringList>
#include <functional>

class ActivationService final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList previewList READ previewList NOTIFY previewListChanged)
    Q_PROPERTY(QStringList resultList READ resultList NOTIFY resultListChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)

  public:
    explicit ActivationService(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                               QObject* parent = nullptr);

    [[nodiscard]] QStringList preview(const QString& workspaceId) const;
    void activate(const QString& workspaceId, std::function<void(LaunchResult, int)> callback);

    [[nodiscard]] QStringList previewList() const;
    [[nodiscard]] QStringList resultList() const;
    [[nodiscard]] bool active() const;

    Q_INVOKABLE void showPreview(const QString& workspaceId);
    Q_INVOKABLE void activateWorkspace(const QString& workspaceId);
    Q_INVOKABLE void cancelActivation();

  Q_SIGNALS:
    void previewListChanged();
    void resultListChanged();
    void activeChanged();

  private:
    [[nodiscard]] LaunchResult openTarget(const LaunchEntry& entry) const;
    void handleResult(int index, LaunchResult result);
    void activateNext();
    void setActive(bool value);

    WorkspaceRepository* m_repository = nullptr;
    ApplicationLauncher* m_launcher = nullptr;
    QList<LaunchEntry> m_entries;
    QStringList m_previewList;
    QStringList m_resultList;
    std::function<void(LaunchResult, int)> m_callback;
    int m_index = 0;
    bool m_active = false;
    bool m_cancelled = false;
};
