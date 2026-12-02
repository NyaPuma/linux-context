#pragma once

#include "domain/ports/window_manager_backend.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QRect>
#include <QSet>
#include <QString>
#include <functional>
#include <optional>

class QLocalSocket;
class QTimer;

struct SwayCommandBuilder {
    // Format/limits validation only. Does NOT prove output/workspace existence in compositor
    // inventory. Restore paths must use the inventory-checked overloads after preflight.
    //
    // Caller boundary: geometry inputs are int-typed. Callers with double values must convert via
    // geometryIntFromDouble() (rejects NaN/Inf/out-of-range; qRounds finite fractions) before
    // calling moveAbsolutePosition/resizeSetPx. Never static_cast<int> an arbitrary double.
    [[nodiscard]] static std::optional<int> geometryIntFromDouble(double value, int min, int max,
                                                                  QString* error = nullptr);
    static std::optional<QByteArray> moveAbsolutePosition(const QString& conId, int x, int y,
                                                          QString* error = nullptr);
    static std::optional<QByteArray> resizeSetPx(const QString& conId, int width, int height,
                                                 QString* error = nullptr);
    static std::optional<QByteArray>
    moveContainerToOutput(const QString& conId, const QString& output, QString* error = nullptr);
    static std::optional<QByteArray> moveContainerToOutput(const QString& conId,
                                                           const QString& output,
                                                           const QSet<QString>& knownOutputs,
                                                           QString* error = nullptr);
    static std::optional<QByteArray> moveContainerToWorkspace(const QString& conId,
                                                              const QString& workspace,
                                                              QString* error = nullptr);
    static std::optional<QByteArray> moveContainerToWorkspace(const QString& conId,
                                                              const QString& workspace,
                                                              const QSet<QString>& knownWorkspaces,
                                                              QString* error = nullptr);
};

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
        RunCommand = 0,
        GetWorkspaces = 1,
        GetOutputs = 3,
        GetTree = 4,
        GetVersion = 7,
    };

    using ResponseCallback = std::function<void(bool, const QByteArray&)>;
    struct Request {
        RequestType type = RequestType::GetVersion;
        QByteArray payload;
        ResponseCallback callback;
    };

    void request(RequestType type, ResponseCallback callback, const QByteArray& payload = {});
    void pump();
    void openSocket();
    void writeRequest();
    void readResponse();
    void complete(const QByteArray& payload);
    void failAll(const QString& error);
    void closeSocket();
    void diagnostics(const QString& message, std::function<void(BackendResult)> callback);
    void runCommand(const QByteArray& payload, std::function<void(bool, QString)> callback);
    // Caminho interno deliberado: restaura apenas comandos pré-validados por preflight C1.
    // Não expõe execução arbitrária de payload.
    void restoreLayoutValidated(const WindowLayout& layout,
                                std::function<void(BackendResult)> callback);

    // TEST-ONLY seam: fake IPC is never proof of real compositor capability (A1).
    // Production capability remains unannounced until a real POC exists.
    void setWritePocEnabledForTests(bool enabled);

    friend class SwayBackendTest;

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
    // A1: POC desativado por omissão; habilitação apenas por seam de teste explícito.
    bool m_writePocEnabledForTests = false;
};
