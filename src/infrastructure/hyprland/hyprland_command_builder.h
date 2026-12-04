#pragma once

#include <QByteArray>
#include <QLatin1String>
#include <QString>
#include <optional>

namespace hyprland_command_builder_detail {

constexpr int kMaxCoordinate = 1000000;
constexpr int kMaxNameLength = 255;

inline void setError(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
}

// Hyprland address: "0x" followed by 1 to 16 hexadecimal digits (Task 2 rule).
inline bool validAddress(const QString& address) {
    if (!address.startsWith(QLatin1String("0x")) || address.size() < 3 || address.size() > 18) {
        return false;
    }
    for (int i = 2; i < address.size(); ++i) {
        const ushort code = address.at(i).unicode();
        const bool hex = (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f') ||
                         (code >= 'A' && code <= 'F');
        if (!hex) {
            return false;
        }
    }
    return true;
}

// Nomes de monitor/workspace: apenas [A-Za-z0-9_.:-], 1..255 caracteres ASCII.
inline bool validName(const QString& name) {
    if (name.isEmpty() || name.size() > kMaxNameLength) {
        return false;
    }
    for (const QChar ch : name) {
        const ushort code = ch.unicode();
        const bool allowed = (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') ||
                             (code >= '0' && code <= '9') || code == '_' || code == '.' ||
                             code == ':' || code == '-';
        if (!allowed) {
            return false;
        }
    }
    return true;
}

inline bool validCoordinate(int value) {
    return value >= -kMaxCoordinate && value <= kMaxCoordinate;
}

inline bool validDimension(int value) {
    return value >= 1 && value <= kMaxCoordinate;
}

} // namespace hyprland_command_builder_detail

// Only place authorized to build Hyprland write expressions (`dispatch hl.dsp.*`).
// Not a QObject, does not accept an arbitrary dispatcher and does not expose a public Lua string: each method
// emits only its fixed form, with all data validated before entering the payload.
struct HyprlandCommandBuilder {
    [[nodiscard]] static std::optional<QByteArray> moveAbsolute(const QString& address, int x,
                                                                int y, QString* error = nullptr) {
        using namespace hyprland_command_builder_detail;
        if (!validAddress(address)) {
            setError(error, QStringLiteral("Hyprland IPC: invalid window address"));
            return std::nullopt;
        }
        if (!validCoordinate(x) || !validCoordinate(y)) {
            setError(error, QStringLiteral("Hyprland IPC: invalid geometry"));
            return std::nullopt;
        }
        return QStringLiteral("dispatch hl.dsp.window.move({ window = \"address:%1\", "
                              "x = %2, y = %3, relative = false })")
            .arg(address)
            .arg(x)
            .arg(y)
            .toUtf8();
    }

    [[nodiscard]] static std::optional<QByteArray> resizePx(const QString& address, int width,
                                                            int height, QString* error = nullptr) {
        using namespace hyprland_command_builder_detail;
        if (!validAddress(address)) {
            setError(error, QStringLiteral("Hyprland IPC: invalid window address"));
            return std::nullopt;
        }
        if (!validDimension(width) || !validDimension(height)) {
            setError(error, QStringLiteral("Hyprland IPC: invalid geometry"));
            return std::nullopt;
        }
        return QStringLiteral("dispatch hl.dsp.window.resize({ window = \"address:%1\", "
                              "x = %2, y = %3, relative = false })")
            .arg(address)
            .arg(width)
            .arg(height)
            .toUtf8();
    }

    [[nodiscard]] static std::optional<QByteArray>
    moveToMonitor(const QString& address, const QString& monitor, QString* error = nullptr) {
        using namespace hyprland_command_builder_detail;
        if (!validAddress(address)) {
            setError(error, QStringLiteral("Hyprland IPC: invalid window address"));
            return std::nullopt;
        }
        if (!validName(monitor)) {
            setError(error, QStringLiteral("Hyprland IPC: monitor invalid"));
            return std::nullopt;
        }
        return QStringLiteral("dispatch hl.dsp.window.move({ window = \"address:%1\", "
                              "monitor = \"%2\" })")
            .arg(address, monitor)
            .toUtf8();
    }

    [[nodiscard]] static std::optional<QByteArray>
    moveToWorkspace(const QString& address, const QString& workspace, QString* error = nullptr) {
        using namespace hyprland_command_builder_detail;
        if (!validAddress(address)) {
            setError(error, QStringLiteral("Hyprland IPC: invalid window address"));
            return std::nullopt;
        }
        if (!validName(workspace)) {
            setError(error, QStringLiteral("Hyprland IPC: workspace invalid"));
            return std::nullopt;
        }
        return QStringLiteral("dispatch hl.dsp.window.move({ window = \"address:%1\", "
                              "workspace = \"%2\" })")
            .arg(address, workspace)
            .toUtf8();
    }
};
