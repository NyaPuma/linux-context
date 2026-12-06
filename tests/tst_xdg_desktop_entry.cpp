#include "domain/launch_entry.h"
#include "infrastructure/xdg_desktop_entry.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

void setVariable(const char* name, const QString& value) {
    qputenv(name, value.toUtf8());
}

class ScopedXdg final {
  public:
    explicit ScopedXdg(const QTemporaryDir& directory) {
        m_oldDataHome = qgetenv("XDG_DATA_HOME");
        m_oldDataDirs = qgetenv("XDG_DATA_DIRS");
        m_applicationsPath = QDir(directory.path()).filePath(QStringLiteral("data/applications"));
        QVERIFY(QDir().mkpath(m_applicationsPath));
        setVariable("XDG_DATA_HOME", QDir(directory.path()).filePath(QStringLiteral("data")));
        setVariable("XDG_DATA_DIRS", QDir(directory.path()).filePath(QStringLiteral("empty-dirs")));
    }

    ~ScopedXdg() {
        qputenv("XDG_DATA_HOME", m_oldDataHome);
        qputenv("XDG_DATA_DIRS", m_oldDataDirs);
    }

    QString writeDesktop(const QString& id, const QByteArray& contents) const {
        const QString path = QDir(m_applicationsPath).filePath(id);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return {};
        }
        file.write(contents);
        file.close();
        return path;
    }

  private:
    QString m_applicationsPath;
    QByteArray m_oldDataHome;
    QByteArray m_oldDataDirs;
};

XdgDesktopEntry makeEntry(const QStringList& execTokens) {
    XdgDesktopEntry entry;
    entry.desktopId = QStringLiteral("org.example.App.desktop");
    entry.name = QStringLiteral("Example App");
    entry.icon = QStringLiteral("example-icon");
    entry.location = QStringLiteral("/usr/share/applications/org.example.App.desktop");
    entry.execTokens = execTokens;
    return entry;
}

LaunchEntry makeLaunch(const QString& path = {}, const QStringList& arguments = {},
                       const QString& workingDirectory = {}) {
    LaunchEntry launch;
    launch.id = QStringLiteral("launch-1");
    launch.workspaceId = QStringLiteral("ws-1");
    launch.desktopId = QStringLiteral("org.example.App.desktop");
    launch.path = path;
    launch.arguments = arguments;
    launch.workingDirectory = workingDirectory;
    return launch;
}

} // namespace

class XdgDesktopEntryTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void findRejectsUnsafeDesktopId();
    void findReturnsNulloptWhenMissing();
    void findParsesBenignEntry();
    void findRejectsMissingExec();
    void findRejectsShellMetaInExec();
    void findRejectsUnknownFieldCode();
    void findParsesQuotedExec();
    void findRejectsFlatpakRunWithInvalidId();

    void buildRejectsEntryError();
    void buildRejectsMissingExec();
    void buildRejectsShellWrapper();
    void buildRejectsArgumentShellMeta();
    void buildAcceptsBenignCommand();
    void buildExpandsPercentEscapesAndFieldCodes();
    void buildRejectsNonStandaloneFileListCode();
    void buildRejectsMultipleFileCodes();
    void buildAcceptsFlatpakRun();
    void buildRejectsFlatpakRunInvalidId();
    void buildValidatesFilePathArgument();
    void buildValidatesUrlArgument();
    void buildValidatesWorkingDirectory();
};

void XdgDesktopEntryTest::findRejectsUnsafeDesktopId() {
    QVERIFY(!XdgDesktopEntry::find(QStringLiteral("../evil.desktop")).has_value());
    QVERIFY(!XdgDesktopEntry::find(QStringLiteral("bad;name.desktop")).has_value());
    QVERIFY(!XdgDesktopEntry::find(QStringLiteral("not-a-desktop")).has_value());
}

void XdgDesktopEntryTest::findReturnsNulloptWhenMissing() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    QVERIFY(!XdgDesktopEntry::find(QStringLiteral("org.example.Missing.desktop")).has_value());
}

void XdgDesktopEntryTest::findParsesBenignEntry() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    xdg.writeDesktop(QStringLiteral("org.example.App.desktop"),
                     "[Desktop Entry]\n"
                     "Type=Application\n"
                     "Name=Example App\n"
                     "Icon=example-icon\n"
                     "Exec=/usr/bin/example --flag %f\n");

    const auto found = XdgDesktopEntry::find(QStringLiteral("org.example.App.desktop"));
    QVERIFY(found.has_value());
    QCOMPARE(found->name, QStringLiteral("Example App"));
    QCOMPARE(found->icon, QStringLiteral("example-icon"));
    QCOMPARE(found->execTokens,
             QStringList({QStringLiteral("/usr/bin/example"), QStringLiteral("--flag"),
                          QStringLiteral("%f")}));
    QVERIFY(found->error.isEmpty());
    QVERIFY(!found->tryExecMissing);
    QVERIFY(found->location.endsWith(QStringLiteral("applications/org.example.App.desktop")));
}

void XdgDesktopEntryTest::findRejectsMissingExec() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    xdg.writeDesktop(QStringLiteral("org.example.NoExec.desktop"),
                     "[Desktop Entry]\nType=Application\nName=No Exec\n");

    const auto found = XdgDesktopEntry::find(QStringLiteral("org.example.NoExec.desktop"));
    QVERIFY(found.has_value());
    QCOMPARE(found->error, QStringLiteral("The .desktop entry has no Exec."));
}

void XdgDesktopEntryTest::findRejectsShellMetaInExec() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    xdg.writeDesktop(QStringLiteral("org.example.Bad.desktop"),
                     "[Desktop Entry]\nType=Application\nExec=/usr/bin/example; rm -rf /\n");

    const auto found = XdgDesktopEntry::find(QStringLiteral("org.example.Bad.desktop"));
    QVERIFY(found.has_value());
    QCOMPARE(found->error, QStringLiteral("Exec contains a shell character."));
}

void XdgDesktopEntryTest::findRejectsUnknownFieldCode() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    xdg.writeDesktop(QStringLiteral("org.example.BadCode.desktop"),
                     "[Desktop Entry]\nType=Application\nExec=/usr/bin/example %x\n");

    const auto found = XdgDesktopEntry::find(QStringLiteral("org.example.BadCode.desktop"));
    QVERIFY(found.has_value());
    QCOMPARE(found->error, QStringLiteral("Exec contains an unknown field code."));
}

void XdgDesktopEntryTest::findParsesQuotedExec() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    xdg.writeDesktop(QStringLiteral("org.example.Quoted.desktop"),
                     "[Desktop Entry]\nType=Application\n"
                     "Exec=/usr/bin/example \"--title=Hello World\" --plain\n");

    const auto found = XdgDesktopEntry::find(QStringLiteral("org.example.Quoted.desktop"));
    QVERIFY(found.has_value());
    QVERIFY(found->error.isEmpty());
    QCOMPARE(found->execTokens,
             QStringList({QStringLiteral("/usr/bin/example"),
                          QStringLiteral("--title=Hello World"),
                          QStringLiteral("--plain")}));
}

void XdgDesktopEntryTest::findRejectsFlatpakRunWithInvalidId() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const ScopedXdg xdg(dir);
    xdg.writeDesktop(QStringLiteral("org.example.Flatpak.desktop"),
                     "[Desktop Entry]\nType=Application\nExec=flatpak run ../evil\n");

    const auto found = XdgDesktopEntry::find(QStringLiteral("org.example.Flatpak.desktop"));
    QVERIFY(found.has_value());
    QCOMPARE(found->error, QStringLiteral("Exec cannot run a shell or pass it a command."));
}

void XdgDesktopEntryTest::buildRejectsEntryError() {
    XdgDesktopEntry entry = makeEntry({QStringLiteral("/usr/bin/example")});
    entry.error = QStringLiteral("broken");
    QString error;
    const auto command = buildLaunchCommand(entry, makeLaunch(), &error);
    QVERIFY(!command.has_value());
    QCOMPARE(error, QStringLiteral("broken"));
}

void XdgDesktopEntryTest::buildRejectsMissingExec() {
    XdgDesktopEntry entry = makeEntry({});
    entry.error.clear();
    QString error;
    const auto command = buildLaunchCommand(entry, makeLaunch(), &error);
    QVERIFY(!command.has_value());
    QCOMPARE(error, QStringLiteral("The .desktop entry has no Exec."));
}

void XdgDesktopEntryTest::buildRejectsShellWrapper() {
    QString error;
    QVERIFY(!buildLaunchCommand(makeEntry({QStringLiteral("bash"), QStringLiteral("-c"),
                                           QStringLiteral("echo hi")}),
                                makeLaunch(), &error)
                 .has_value());
    QCOMPARE(error, QStringLiteral("Exec cannot run a shell or pass it a command."));

    error.clear();
    QVERIFY(!buildLaunchCommand(makeEntry({QStringLiteral("/usr/bin/env"), QStringLiteral("sh")}),
                                makeLaunch(), &error)
                 .has_value());
    QCOMPARE(error, QStringLiteral("Exec cannot run a shell or pass it a command."));

    error.clear();
    QVERIFY(!buildLaunchCommand(makeEntry({QStringLiteral("xdg-open"), QStringLiteral("-c"),
                                           QStringLiteral("hi")}),
                                makeLaunch(), &error)
                 .has_value());
    QCOMPARE(error, QStringLiteral("Exec cannot run a shell or pass it a command."));
}

void XdgDesktopEntryTest::buildRejectsArgumentShellMeta() {
    QString error;
    const auto command = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example")}),
        makeLaunch({}, {QStringLiteral("--ok"), QStringLiteral("bad;rm")}), &error);
    QVERIFY(!command.has_value());
    QCOMPARE(error, QStringLiteral("An argument contains a shell character."));
}

void XdgDesktopEntryTest::buildAcceptsBenignCommand() {
    QString error;
    const auto command = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("--flag")}),
        makeLaunch({}, {QStringLiteral("--extra")}), &error);
    QVERIFY2(command.has_value(), qPrintable(error));
    QCOMPARE(command->program, QStringLiteral("/usr/bin/example"));
    QCOMPARE(command->arguments, QStringList({QStringLiteral("--flag"), QStringLiteral("--extra")}));
    QVERIFY(command->workingDirectory.isEmpty());
}

void XdgDesktopEntryTest::buildExpandsPercentEscapesAndFieldCodes() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filePath = QDir(dir.path()).filePath(QStringLiteral("note.txt"));
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("hi");
    file.close();

    XdgDesktopEntry entry = makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%%"),
                                       QStringLiteral("%f"), QStringLiteral("%i"),
                                       QStringLiteral("%c"), QStringLiteral("%k")});
    QString error;
    const auto command = buildLaunchCommand(entry, makeLaunch(filePath), &error);
    QVERIFY2(command.has_value(), qPrintable(error));
    QCOMPARE(command->arguments.at(0), QStringLiteral("%"));
    QCOMPARE(command->arguments.at(1), QFileInfo(filePath).absoluteFilePath());
    QCOMPARE(command->arguments.at(2), QStringLiteral("--icon"));
    QCOMPARE(command->arguments.at(3), QStringLiteral("example-icon"));
    QCOMPARE(command->arguments.at(4), QStringLiteral("Example App"));
    QCOMPARE(command->arguments.at(5), entry.location);

    // %u with http URL
    XdgDesktopEntry urlEntry = makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%u")});
    error.clear();
    const auto urlCmd = buildLaunchCommand(urlEntry,
                                           makeLaunch(QStringLiteral("https://example.com/path?q=1")),
                                           &error);
    QVERIFY2(urlCmd.has_value(), qPrintable(error));
    QCOMPARE(urlCmd->arguments, QStringList({QStringLiteral("https://example.com/path?q=1")}));

    // %U standalone with URL list value (single URL in our model)
    XdgDesktopEntry listUrl = makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%U")});
    error.clear();
    const auto listUrlCmd = buildLaunchCommand(listUrl,
                                               makeLaunch(QStringLiteral("mailto:test@example.com")),
                                               &error);
    QVERIFY2(listUrlCmd.has_value(), qPrintable(error));
    QCOMPARE(listUrlCmd->arguments, QStringList({QStringLiteral("mailto:test@example.com")}));

    // %F standalone with file
    XdgDesktopEntry listFile = makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%F")});
    error.clear();
    const auto listFileCmd = buildLaunchCommand(listFile, makeLaunch(filePath), &error);
    QVERIFY2(listFileCmd.has_value(), qPrintable(error));
    QCOMPARE(listFileCmd->arguments, QStringList({QFileInfo(filePath).absoluteFilePath()}));
}

void XdgDesktopEntryTest::buildRejectsNonStandaloneFileListCode() {
    QString error;
    const auto command = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("--files=%F")}),
        makeLaunch(QStringLiteral("/tmp/nope.txt")), &error);
    QVERIFY(!command.has_value());
    QCOMPARE(error, QStringLiteral("%F and %U can only be standalone arguments."));
}

void XdgDesktopEntryTest::buildRejectsMultipleFileCodes() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString filePath = QDir(dir.path()).filePath(QStringLiteral("note.txt"));
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("hi");
    file.close();

    QString error;
    const auto command = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%f"), QStringLiteral("%u")}),
        makeLaunch(filePath), &error);
    QVERIFY(!command.has_value());
    QCOMPARE(error, QStringLiteral("Exec uses more than one file or URL field code."));
}

void XdgDesktopEntryTest::buildAcceptsFlatpakRun() {
    QString error;
    const auto command = buildLaunchCommand(
        makeEntry({QStringLiteral("flatpak"), QStringLiteral("run"),
                   QStringLiteral("org.kde.Kate")}),
        makeLaunch(), &error);
    QVERIFY2(command.has_value(), qPrintable(error));
    QCOMPARE(command->program, QStringLiteral("flatpak"));
    QCOMPARE(command->arguments,
             QStringList({QStringLiteral("run"), QStringLiteral("org.kde.Kate")}));
}

void XdgDesktopEntryTest::buildRejectsFlatpakRunInvalidId() {
    QString error;
    QVERIFY(!buildLaunchCommand(makeEntry({QStringLiteral("flatpak"), QStringLiteral("run"),
                                           QStringLiteral("../evil")}),
                                makeLaunch(), &error)
                 .has_value());
    QCOMPARE(error, QStringLiteral("Exec cannot run a shell or pass it a command."));

    error.clear();
    QVERIFY(!buildLaunchCommand(makeEntry({QStringLiteral("flatpak"), QStringLiteral("run"),
                                           QStringLiteral("org.kde.Kate;rm")}),
                                makeLaunch(), &error)
                 .has_value());
    QCOMPARE(error, QStringLiteral("Exec cannot run a shell or pass it a command."));
}

void XdgDesktopEntryTest::buildValidatesFilePathArgument() {
    QString error;
    const auto missing = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%f")}),
        makeLaunch(QStringLiteral("/tmp/definitely-missing-linux-context-file.txt")), &error);
    QVERIFY(!missing.has_value());
    QCOMPARE(error, QStringLiteral("The specified file does not exist."));

    error.clear();
    const auto traversal = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%f")}),
        makeLaunch(QStringLiteral("/tmp/../etc/passwd")), &error);
    QVERIFY(!traversal.has_value());
    QCOMPARE(error, QStringLiteral("The file path is invalid."));
}

void XdgDesktopEntryTest::buildValidatesUrlArgument() {
    QString error;
    const auto badScheme = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%u")}),
        makeLaunch(QStringLiteral("ftp://example.com/file")), &error);
    QVERIFY(!badScheme.has_value());
    QCOMPARE(error, QStringLiteral("The specified URL is not supported."));

    error.clear();
    const auto traversal = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example"), QStringLiteral("%u")}),
        makeLaunch(QStringLiteral("https://example.com/../secret")), &error);
    QVERIFY(!traversal.has_value());
    QCOMPARE(error, QStringLiteral("The URL is invalid."));
}

void XdgDesktopEntryTest::buildValidatesWorkingDirectory() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QString error;
    const auto ok = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example")}),
        makeLaunch({}, {}, dir.path()), &error);
    QVERIFY2(ok.has_value(), qPrintable(error));
    QCOMPARE(ok->workingDirectory, QFileInfo(dir.path()).absoluteFilePath());

    error.clear();
    const auto missing = buildLaunchCommand(
        makeEntry({QStringLiteral("/usr/bin/example")}),
        makeLaunch({}, {}, QDir(dir.path()).filePath(QStringLiteral("nope"))), &error);
    QVERIFY(!missing.has_value());
    QCOMPARE(error, QStringLiteral("The specified working directory does not exist."));
}

QTEST_MAIN(XdgDesktopEntryTest)
#include "tst_xdg_desktop_entry.moc"
