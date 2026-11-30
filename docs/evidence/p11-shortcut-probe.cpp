// Helper apenas para evidência: compila o GlobalShortcutManager de produto para observar
// em tempo real a reacção da app a mudanças externas no KGlobalAccel.
#include "application/global_shortcut_manager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QKeySequence>
#include <QStringList>
#include <QTimer>
#include <cstdio>

namespace {
void say(const QString& message) {
    std::fprintf(stderr, "%s\n", message.toLocal8Bit().constData());
    std::fflush(stderr);
}
} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (argc < 3) {
        std::fprintf(stderr, "uso: p11-shortcut-probe keycode <seq>\n"
                             "     p11-shortcut-probe watch <id> <seq> <ms> [componentName]\n");
        return 2;
    }
    const QString mode = QString::fromLocal8Bit(argv[1]);
    app.setApplicationName(
        mode == QLatin1String("keycode")
            ? QStringLiteral("p11-shortcut-probe")
            : (argc > 5 ? QString::fromLocal8Bit(argv[5]) : QStringLiteral("Linux Context")));

    if (mode == QLatin1String("keycode")) {
        const QKeySequence sequence =
            QKeySequence::fromString(QString::fromLocal8Bit(argv[2]), QKeySequence::PortableText);
        say(QStringLiteral("KEYCODE seq=%1 empty=%2 keys=%3")
                .arg(QString::fromLocal8Bit(argv[2]),
                     sequence.isEmpty() ? QStringLiteral("true") : QStringLiteral("false"),
                     QString::number(sequence[0])));
        return 0;
    }

    if (mode != QLatin1String("watch")) {
        std::fprintf(stderr, "modo desconhecido: %s\n", argv[1]);
        return 2;
    }
    const QString id = QString::fromLocal8Bit(argv[2]);
    const QString requested = QString::fromLocal8Bit(argv[3]);
    const int duration = QString::fromLocal8Bit(argv[4]).toInt();

    GlobalShortcutManager manager;
    QObject::connect(&manager, &GlobalShortcutManager::shortcutChanged, &manager,
                     [&id](const QString& workspaceId, const QString& sequence) {
                         say(QStringLiteral("SIGNAL shortcutChanged id=%1 seq='%2' pid=%3")
                                 .arg(workspaceId, sequence,
                                      QString::number(QCoreApplication::applicationPid())));
                     });
    QObject::connect(&manager, &GlobalShortcutManager::contextsChanged, &manager, []() {
        say(QStringLiteral("SIGNAL contextsChanged pid=%1")
                .arg(QString::number(QCoreApplication::applicationPid())));
    });

    manager.sync({id});
    const bool ok = manager.setShortcut(id, requested);
    const QKeySequence keySequence =
        QKeySequence::fromString(requested, QKeySequence::PortableText);
    say(QStringLiteral("PROBE pid=%1 component=%2 id=%3 requested=%4 keycode=%5 "
                       "setShortcut=%6 readback='%7' error='%8'")
            .arg(QString::number(QCoreApplication::applicationPid()),
                 QCoreApplication::applicationName(), id, requested,
                 QString::number(keySequence[0]),
                 ok ? QStringLiteral("true") : QStringLiteral("false"), manager.shortcut(id),
                 manager.errorMessage()));

    QTimer::singleShot(duration, &app, &QCoreApplication::quit);
    return app.exec();
}
