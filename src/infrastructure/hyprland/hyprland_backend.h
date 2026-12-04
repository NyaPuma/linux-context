#pragma once

#include "domain/ports/window_manager_backend.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <array>
#include <functional>
#include <optional>

class QLocalSocket;
class QTimer;

// Read-only Hyprland IPC adapter: one command per connection, no moves and no factory registration.
class HyprlandBackend final : public QObject, public WindowManagerBackend {
  public:
    explicit HyprlandBackend(QObject* parent = nullptr);
    ~HyprlandBackend() override;

    [[nodiscard]] QString backendId() const override;
    [[nodiscard]] QSet<Capability> capabilities() const override;
    [[nodiscard]] QString backendVersion() const override;
    [[nodiscard]] QString lastError() const override;

    void initialize(std::function<void(CapabilityStatus)> callback) override;
    void listWindows(std::function<void(BackendResult)> callback) override;
    void listDisplays(std::function<void(BackendResult)> callback) override;
    void captureLayout(std::function<void(BackendResult)> callback) override;
    void restoreLayout(const WindowLayout& layout,
                       std::function<void(BackendResult)> callback) override;

  private:
    using ResponseCallback = std::function<void(bool, const QByteArray&)>;
    struct Request {
        QByteArray command;
        ResponseCallback callback;
    };

    void request(QByteArray command, ResponseCallback callback);
    using DispatchCallback = std::function<void(CapabilityStatus, const QString&)>;
    [[nodiscard]] bool supportsDispatch() const;
    void dispatch(const QByteArray& payload, DispatchCallback callback);
    void pump();
    void openSocket();
    void writeRequest();
    void readResponse();
    void finishResponse();
    void complete();
    void failAll(const QString& error);
    void closeSocket();
    void cancelAll(const QString& reason);
    void diagnostics(const QString& message, std::function<void(BackendResult)> callback);
    void captureValidated(std::function<void(BackendResult)> callback);
    void restoreValidated(const WindowLayout& layout, std::function<void(BackendResult)> callback);

    friend class HyprlandBackendTest; // TEST-ONLY: fake IPC does not prove real capability.

  public:
    [[nodiscard]] static bool validInstanceSignature(const QString& signature);
    [[nodiscard]] static bool validRuntimeDir(const QString& runtimeDir);

    // TEST-ONLY seam (A1): fake IPC is never proof of real compositor capability.
    // Production capture remains Unsupported until a real POC exists.
    void setWritePocEnabledForTests(bool enabled);

  private:
    QLocalSocket* m_socket = nullptr;
    QTimer* m_timeout = nullptr;
    QString m_socketPath;
    QString m_version;
    // major/minor/patch validated; -1 while the version has not been probed (dispatch gate).
    std::array<int, 3> m_versionNumbers = {-1, -1, 0};
    QString m_lastError;
    QSet<Capability> m_capabilities;
    QByteArray m_buffer;
    QList<Request> m_queue;
    std::optional<Request> m_current;
    // A1: POC disabled by default; enabled only through an explicit test seam.
    bool m_writePocEnabledForTests = false;
};
