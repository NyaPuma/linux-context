#include <KGlobalAccel>
#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QKeySequence>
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
    if (argc < 4) {
        std::fprintf(stderr, "uso: ga_probe <componente> <sequencia> <ms>\n");
        return 2;
    }
    const QString component = QString::fromLocal8Bit(argv[1]);
    app.setApplicationName(component);
    const QString text = QString::fromLocal8Bit(argv[2]);
    const int holdMs = QString::fromLocal8Bit(argv[3]).toInt();
    const QKeySequence seq = QKeySequence::fromString(text, QKeySequence::PortableText);
    say(QStringLiteral("PROBE pid=%1 component=%2 seq=%3 keyCode=%4")
            .arg(QCoreApplication::applicationPid())
            .arg(component, text,
                 QString::number(seq.isEmpty() ? -1 : static_cast<int>(seq[0]))));
    say(QStringLiteral("availableBefore=%1")
            .arg(KGlobalAccel::isGlobalShortcutAvailable(seq, component)));
    QAction action(&app);
    action.setObjectName(QStringLiteral("p10t8-probe-action-") + component);
    action.setText(QStringLiteral("Sonda %1").arg(component));
    const bool ok = KGlobalAccel::self()->setShortcut(&action, {seq}, KGlobalAccel::NoAutoloading);
    QStringList stored;
    for (const QKeySequence& s : KGlobalAccel::self()->shortcut(&action)) {
        stored << s.toString(QKeySequence::PortableText);
    }
    say(QStringLiteral("setShortcut=%1 stored=[%2] availableAfter=%3")
            .arg(ok)
            .arg(stored.join(QLatin1Char(',')))
            .arg(KGlobalAccel::isGlobalShortcutAvailable(seq, component)));
    QTimer::singleShot(holdMs, &app, &QCoreApplication::quit);
    return app.exec();
}
