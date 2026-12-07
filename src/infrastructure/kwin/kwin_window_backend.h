#pragma once

#include "domain/ports/window_manager_backend.h"
#include "infrastructure/window_protocol.h"

#include <QDBusAbstractAdaptor>
#include <QDBusContext>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>
#include <memory>
#include <optional>

class WindowProtocolSession;

class KWinAgentAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.linuxcontext.Agent1")

  public:
    explicit KWinAgentAdaptor(WindowProtocolSession* protocol, QObject* parent,
                              std::optional<uint> allowedUid = std::nullopt);

    [[nodiscard]] static bool uidIsAllowed(uint uid);

  public Q_SLOTS:
    void PushState(const QString& requestId, const QString& payloadJson);
    void PushResult(const QString& requestId, const QString& payloadJson);
    QString NextCommand() const;

  private:
    void push(const QString& requestId, const QString& payloadJson);
    [[nodiscard]] bool canProcess(const QString& payloadJson) const;
    [[nodiscard]] bool peerIsAllowed() const;

    WindowProtocolSession* m_protocol = nullptr;
    std::optional<uint> m_allowedUid;
};

class KWinWindowBackend final : public QObject, public WindowManagerBackend, public QDBusContext {
  public:
    explicit KWinWindowBackend(QObject* parent = nullptr);
    ~KWinWindowBackend() override;

    void initialize(std::function<void(CapabilityStatus)> callback) override;

    [[nodiscard]] QString backendId() const override;
    [[nodiscard]] QSet<Capability> capabilities() const override;

    void listWindows(std::function<void(BackendResult)> callback) override;
    void listDisplays(std::function<void(BackendResult)> callback) override;
    void subscribeWindowEvents(std::function<void(WindowInfo, bool)> callback) override;
    void captureLayout(std::function<void(BackendResult)> callback) override;
    void restoreLayout(const WindowLayout& layout,
                       std::function<void(BackendResult)> callback) override;

    void moveWindow(const WindowProtocol::WindowTarget& target, int desktop, int screen,
                    std::function<void(BackendResult)> callback);
    void switchDesktop(int desktop, int screen, std::function<void(BackendResult)> callback);

    [[nodiscard]] bool installScript(QString* error) const;
    [[nodiscard]] static QString scriptDirectory();
    [[nodiscard]] QString lastError() const override;
    void shutdown();
    void unloadScript(const QString& scriptPath,
                      const QString& service = QStringLiteral("org.kde.KWin"));

  private:
    void run(Capability capability, WindowProtocol::CommandKind kind,
             const QList<WindowProtocol::WindowTarget>& targets, int desktop, int screen,
             std::function<void(BackendResult)> callback);
    void finishInitialize(CapabilityStatus status, const QString& message,
                          const std::function<void(CapabilityStatus)>& callback);

    QString m_lastError;
    QString m_scriptPath;
    QSet<Capability> m_capabilities;
    std::function<void(WindowInfo, bool)> m_windowEventCallback;
    std::unique_ptr<WindowProtocolSession> m_protocol;
};
