#pragma once

#include "domain/ports/window_manager_backend.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>
#include <optional>

class QLocalSocket;
class QTimer;

// Adaptador Sway/i3 IPC somente leitura: sem movimentos e sem registo na fábrica da aplicação.
class SwayBackend final : public QObject, public WindowManagerBackend {
  public:
    explicit SwayBackend(QObject* parent = nullptr);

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
    enum class RequestType : quint32 {
        GetWorkspaces = 1,
        GetOutputs = 3,
        GetTree = 4,
        GetVersion = 7,
    };

    using ResponseCallback = std::function<void(bool, const QByteArray&)>;
    struct Request {
        RequestType type = RequestType::GetVersion;
        ResponseCallback callback;
    };

    void request(RequestType type, ResponseCallback callback);
    void pump();
    void openSocket();
    void writeRequest();
    void readResponse();
    void complete(const QByteArray& payload);
    void failAll(const QString& error);
    void closeSocket();
    void diagnostics(const QString& message, std::function<void(BackendResult)> callback);

    QLocalSocket* m_socket = nullptr;
    QTimer* m_timeout = nullptr;
    QString m_socketPath;
    QString m_version;
    QString m_lastError;
    QSet<Capability> m_capabilities;
    QByteArray m_buffer;
    QList<Request> m_queue;
    std::optional<Request> m_current;
    std::optional<quint32> m_expectedLength;
};
