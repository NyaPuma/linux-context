#pragma once

#include "domain/ports/window_manager_backend.h"

#include <QHash>
#include <QJsonObject>
#include <QLatin1String>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

class QTimer;

namespace WindowProtocol {

inline constexpr int kVersion = 2;
inline constexpr QLatin1String kName{"org.linuxcontext.kwin.v2"};
inline constexpr int kMaxRestoreRetries = 3;
inline constexpr int kRestoreRetryDelayMs = 150;

enum class CommandKind { List, Capture, Restore, Move, SwitchDesktop, ListDisplays };

struct WindowTarget final {
    QString windowId;
    QRect geometry;
    int desktop = -1;
    int screen = -1;
    QString outputName;
    QString outputSerial;
};

struct Command final {
    QString id;
    CommandKind kind = CommandKind::List;
    QList<WindowTarget> targets;
    int desktop = -1;
    int screen = -1;
};

struct Result final {
    QString id;
    CapabilityStatus status = CapabilityStatus::Failed;
    QString message;
    QList<WindowInfo> windows;
    QList<DisplayInfo> displays;
    QStringList missingWindows;
    QStringList immutableWindows;
    QStringList unavailableMonitors;
};

[[nodiscard]] QString commandName(CommandKind kind);
[[nodiscard]] std::optional<CommandKind> commandKindFromString(const QString& value);
[[nodiscard]] QString statusName(CapabilityStatus status);
[[nodiscard]] CapabilityStatus statusFromName(const QString& value);

[[nodiscard]] QJsonObject toJson(const Command& command);
[[nodiscard]] std::optional<Command> commandFromJson(const QJsonObject& json,
                                                     QString* error = nullptr);
[[nodiscard]] QJsonObject toJson(const Result& result);
[[nodiscard]] std::optional<Result> resultFromJson(const QJsonObject& json,
                                                   QString* error = nullptr);
[[nodiscard]] BackendResult toBackendResult(const Result& result);

// The restore command must carry the captured output identity, not only the legacy index.
[[nodiscard]] WindowTarget targetFromRule(const WindowRule& rule);

// Helper de teste/protocolo: em produção quem resolve o ecrã é o script KWin (resolveScreen
// em main.js); o backend C++ apenas transporta outputName/outputSerial.
// Returns -1 when the named/serialised output does not exist (no silent fallback).
[[nodiscard]] int resolveOutputIndex(const QList<WindowInfo>& outputs, const WindowTarget& target);

} // namespace WindowProtocol

class WindowProtocolSession final : public QObject {
    Q_OBJECT

  public:
    struct PendingRequest final {
        std::function<void(BackendResult)> callback;
        QString commandJson;
        WindowProtocol::CommandKind kind = WindowProtocol::CommandKind::List;
        QTimer* timer = nullptr;
        int attempts = 0;
    };

    explicit WindowProtocolSession(int timeoutMs = 3000, QObject* parent = nullptr);
    ~WindowProtocolSession() override;

    void execute(const WindowProtocol::Command& command,
                 std::function<void(BackendResult)> callback);
    void handleMessage(const QJsonObject& message);
    void handleStateMessage(const QJsonObject& message);
    [[nodiscard]] QString nextCommand();
    [[nodiscard]] int pendingCount() const;
    void cancelPending(const QString& message);

  Q_SIGNALS:
    void windowEvents(const WindowInfo& info, bool added);

  private:
    void complete(const QString& id, BackendResult result);

    QStringList m_outbox;
    QHash<QString, PendingRequest> m_pending;
    int m_timeoutMs = 3000;
};
