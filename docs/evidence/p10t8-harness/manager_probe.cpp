#include "application/global_shortcut_manager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QStringList>

#include <cstdio>

namespace {
QString yn(bool value) {
    return value ? QStringLiteral("true") : QStringLiteral("false");
}
void say(const QString& message) {
    std::fprintf(stderr, "%s\n", message.toLocal8Bit().constData());
    std::fflush(stderr);
}
} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Linux Context"));
    if (argc < 3) {
        std::fprintf(stderr, "uso: manager_probe <set|read|clear|remove|dup> <id> [seq] [id2]\n");
        return 2;
    }
    const QString mode = QString::fromLocal8Bit(argv[1]);
    const QString id = QString::fromLocal8Bit(argv[2]);
    const QString seq = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QString();
    GlobalShortcutManager manager;
    say(QStringLiteral("MANAGER pid=%1 component=%2 mode=%3 id=%4 seq=%5")
            .arg(QString::number(QCoreApplication::applicationPid()),
                 QCoreApplication::applicationName(), mode, id, seq));
    manager.sync({id});
    if (mode == QLatin1String("set")) {
        const bool ok = manager.setShortcut(id, seq);
        say(QStringLiteral("setShortcut=%1 readback=%2 error=%3")
                .arg(yn(ok), manager.shortcut(id), manager.errorMessage()));
    } else if (mode == QLatin1String("read")) {
        say(QStringLiteral("readback=%1 error=%2")
                .arg(manager.shortcut(id), manager.errorMessage()));
    } else if (mode == QLatin1String("clear")) {
        say(QStringLiteral("before=%1").arg(manager.shortcut(id)));
        const bool ok = manager.clearShortcut(id);
        say(QStringLiteral("clearShortcut=%1 after=%2").arg(yn(ok), manager.shortcut(id)));
    } else if (mode == QLatin1String("remove")) {
        say(QStringLiteral("before=%1").arg(manager.shortcut(id)));
        manager.sync({});
        say(QStringLiteral("afterSyncEmpty=%1 ids=%2")
                .arg(manager.shortcut(id), manager.workspaceIds().join(QLatin1Char(','))));
    } else if (mode == QLatin1String("dup")) {
        const QString id2 =
            argc > 4 ? QString::fromLocal8Bit(argv[4]) : QStringLiteral("ws-second");
        manager.sync({id, id2});
        const bool first = manager.setShortcut(id, seq);
        const bool second = manager.setShortcut(id2, seq);
        say(QStringLiteral("first=%1 duplicate=%2 secondReadback=%3 error=%4")
                .arg(yn(first), yn(second), manager.shortcut(id2), manager.errorMessage()));
        const bool other = manager.setShortcut(id2, QStringLiteral("Ctrl+Alt+Shift+F29"));
        say(QStringLiteral("freeSequenceOnSecond=%1 secondReadback=%2 error=%3")
                .arg(yn(other), manager.shortcut(id2), manager.errorMessage()));
    } else {
        std::fprintf(stderr, "modo desconhecido: %s\n", mode.toLocal8Bit().constData());
        return 2;
    }
    return 0;
}
