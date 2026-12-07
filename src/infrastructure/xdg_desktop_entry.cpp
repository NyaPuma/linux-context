#include "xdg_desktop_entry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

namespace {

constexpr qsizetype maxDesktopFileBytes = 1'048'576;

void fail(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
}

bool safeDesktopId(const QString& id) {
    if (!id.endsWith(u".desktop") || id.contains(QStringLiteral(".."))) {
        return false;
    }
    return std::ranges::all_of(id, [](QChar character) {
        return character.isLetterOrNumber() || character == u'.' || character == u'-' ||
               character == u'_' || character == u'@' || character == u'+';
    });
}

QStringList desktopDirectories() {
    QStringList directories;
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    directories.append(dataHome.isEmpty() ? QDir::home().filePath(QStringLiteral(".local/share"))
                                          : QString::fromLocal8Bit(dataHome));

    const QByteArray dataDirs = qgetenv("XDG_DATA_DIRS");
    const QStringList system =
        dataDirs.isEmpty()
            ? QStringList({QStringLiteral("/usr/local/share"), QStringLiteral("/usr/share")})
            : QString::fromLocal8Bit(dataDirs).split(u':', Qt::SkipEmptyParts);
    for (const QString& directory : system) {
        directories.append(directory);
    }
    return directories;
}

// shortcut: any '$' is rejected, even when escaped; upgrade only with a careful XDG escape parser.
bool shellMeta(const QChar character) {
    return character == u';' || character == u'|' || character == u'`' || character == u'$' ||
           character == u'>' || character == u'<' || character == u'&' || character == u'\n' ||
           character == u'\r';
}

bool safeArgument(const QString& argument) {
    return std::ranges::none_of(argument, shellMeta);
}

// shortcut: deny-list only, except for the narrow "flatpak run <app-id>" form;
// upgrade to a real Exec validator if new wrappers appear.
bool validFlatpakAppId(const QString& id) {
    const QStringList parts = id.split(u'.', Qt::KeepEmptyParts);
    if (parts.size() < 3) {
        return false;
    }
    return std::ranges::all_of(parts, [](const QString& part) {
        static const QRegularExpression segment(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_-]*$"));
        return segment.match(part).hasMatch();
    });
}

bool hasShellCommandArgument(const QStringList& tokens) {
    return std::ranges::any_of(tokens, [](const QString& token) {
        return token == QStringLiteral("-c") || token == QStringLiteral("/c");
    });
}

bool safeExec(const QStringList& tokens) {
    if (tokens.isEmpty() || hasShellCommandArgument(tokens)) {
        return false;
    }
    static const QStringList blocked{
        QStringLiteral("sh"),          QStringLiteral("bash"),    QStringLiteral("dash"),
        QStringLiteral("zsh"),         QStringLiteral("ksh"),     QStringLiteral("fish"),
        QStringLiteral("csh"),         QStringLiteral("tcsh"),    QStringLiteral("env"),
        QStringLiteral("pkexec"),      QStringLiteral("sudo"),    QStringLiteral("xargs"),
        QStringLiteral("nohup"),       QStringLiteral("setsid"),  QStringLiteral("nice"),
        QStringLiteral("flatpak-run"), QStringLiteral("toolbox"), QStringLiteral("distrobox"),
    };
    const QString program = QFileInfo(tokens.constFirst()).fileName().toLower();
    if (blocked.contains(program)) {
        return false;
    }
    if (program == QStringLiteral("flatpak")) {
        return tokens.size() >= 3 && tokens.at(1) == QStringLiteral("run") &&
               validFlatpakAppId(tokens.at(2));
    }
    return true;
}

bool validFieldCodes(const QString& token) {
    for (qsizetype index = 0; index < token.size(); ++index) {
        if (token.at(index) != u'%') {
            continue;
        }
        ++index;
        if (index >= token.size() || !QStringLiteral("fFuUickdDnNvme%").contains(token.at(index))) {
            return false;
        }
    }
    return true;
}

bool tokenizeExec(const QString& exec, QStringList& tokens, QString* error) {
    QString current;
    bool quoted = false;
    bool hasToken = false;
    for (qsizetype index = 0; index < exec.size(); ++index) {
        const QChar character = exec.at(index);
        if (shellMeta(character)) {
            fail(error, QStringLiteral("Exec contains a shell character."));
            return false;
        }
        if (character == u'"') {
            quoted = !quoted;
            hasToken = true;
            continue;
        }
        if (character.isSpace() && !quoted) {
            if (hasToken) {
                tokens.append(current);
                current.clear();
                hasToken = false;
            }
            continue;
        }
        if (character == u'\\' && quoted && index + 1 < exec.size()) {
            const QChar escaped = exec.at(index + 1);
            if (escaped == u'"' || escaped == u'`' || escaped == u'$' || escaped == u'\\') {
                current.append(escaped);
                ++index;
                hasToken = true;
                continue;
            }
        }
        current.append(character);
        hasToken = true;
    }
    if (quoted) {
        fail(error, QStringLiteral("Exec has an unclosed quote."));
        return false;
    }
    if (hasToken) {
        tokens.append(current);
    }
    const bool valid =
        std::ranges::all_of(tokens, [](const QString& token) { return validFieldCodes(token); });
    if (!valid) {
        fail(error, QStringLiteral("Exec contains an unknown field code."));
        return false;
    }
    return true;
}

QString valueOf(const QByteArray& line) {
    const qsizetype separator = line.indexOf('=');
    return separator < 0 ? QString() : QString::fromUtf8(line.sliced(separator + 1)).trimmed();
}

} // namespace

namespace {

void parseDesktopEntryLine(const QByteArray& line, bool* inDesktopGroup, XdgDesktopEntry* result,
                           QString* tryExec) {
    if (line.isEmpty() || line.startsWith('#')) {
        return;
    }
    if (line.startsWith('[')) {
        *inDesktopGroup = line == "[Desktop Entry]";
        return;
    }
    if (!*inDesktopGroup) {
        return;
    }
    const QString key = QString::fromUtf8(line.split('=').constFirst()).trimmed();
    const QString value = valueOf(line);
    if (key == QStringLiteral("Name")) {
        result->name = value;
    } else if (key == QStringLiteral("Icon")) {
        result->icon = value;
    } else if (key == QStringLiteral("NoDisplay")) {
        result->noDisplay = value.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
    } else if (key == QStringLiteral("TryExec")) {
        *tryExec = value;
    } else if (key == QStringLiteral("Exec")) {
        QString error;
        if (!tokenizeExec(value, result->execTokens, &error)) {
            result->error = std::move(error);
        }
    }
}

void finalizeDesktopEntry(const QString& tryExec, XdgDesktopEntry* result) {
    if (result->error.isEmpty() && !tryExec.isEmpty() &&
        QStandardPaths::findExecutable(tryExec).isEmpty()) {
        result->tryExecMissing = true;
    }
    if (result->error.isEmpty() && result->execTokens.isEmpty()) {
        result->error = QStringLiteral("The .desktop entry has no Exec.");
    }
    if (result->error.isEmpty() && !safeExec(result->execTokens)) {
        result->error = QStringLiteral("Exec cannot run a shell or pass it a command.");
    }
}

} // namespace

// complex XDG exec parsing; split would obscure spec-driven control flow
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
std::optional<XdgDesktopEntry> XdgDesktopEntry::find(const QString& desktopId) {
    if (!safeDesktopId(desktopId)) {
        return std::nullopt;
    }

    for (const QString& directory : desktopDirectories()) {
        const QString location =
            QDir(directory).filePath(QStringLiteral("applications/") + desktopId);
        const QFileInfo info(location);
        if (!info.isFile()) {
            continue;
        }

        XdgDesktopEntry result;
        result.desktopId = desktopId;
        result.location = location;
        if (info.size() > maxDesktopFileBytes) {
            result.error = QStringLiteral("The .desktop file is too large.");
            return result;
        }

        QFile file(location);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        bool inDesktopGroup = false;
        QString tryExec;
        while (!file.atEnd()) {
            parseDesktopEntryLine(file.readLine().trimmed(), &inDesktopGroup, &result, &tryExec);
        }
        finalizeDesktopEntry(tryExec, &result);
        return result;
    }
    return std::nullopt;
}

namespace {

// complex XDG field-code expansion; split would obscure spec-driven control flow
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
template <typename FileArg, typename UrlArg>
bool expandExecToken(const QString& token, const XdgDesktopEntry& application,
                     const LaunchEntry& entry, bool* fileCodeUsed, QString* expanded,
                     const FileArg& fileArgument, const UrlArg& urlArgument, QString* error) {
    for (qsizetype position = 0; position < token.size(); ++position) {
        if (token.at(position) != u'%') {
            expanded->append(token.at(position));
            continue;
        }
        const QChar code = token.at(++position);
        if (code == u'%') {
            expanded->append(u'%');
            continue;
        }
        if (code == u'i' || code == u'c' || code == u'k') {
            if (code == u'i') {
                expanded->append(application.icon);
            } else if (code == u'c') {
                expanded->append(application.name.isEmpty() ? application.desktopId
                                                            : application.name);
            } else {
                expanded->append(application.location);
            }
            continue;
        }
        if (code == u'd' || code == u'D' || code == u'n' || code == u'N' || code == u'v' ||
            code == u'm' || code == u'e') {
            continue; // obsolete codes
        }
        if (code == u'f' || code == u'F' || code == u'u' || code == u'U') {
            if ((code == u'F' || code == u'U') && token.size() > 2) {
                fail(error, QStringLiteral("%F and %U can only be standalone arguments."));
                return false;
            }
            if (*fileCodeUsed) {
                fail(error, QStringLiteral("Exec uses more than one file or URL field code."));
                return false;
            }
            *fileCodeUsed = true;
            if (entry.path.isEmpty()) {
                continue;
            }
            QString value;
            if (code == u'f' || code == u'F') {
                if (!fileArgument(value)) {
                    return false;
                }
            } else if (!urlArgument(value)) {
                return false;
            }
            expanded->append(value);
            continue;
        }
        fail(error, QStringLiteral("Exec contains an unknown field code."));
        return false;
    }
    return true;
}

} // namespace

// complex XDG exec parsing; split would obscure spec-driven control flow
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
std::optional<LaunchCommand> buildLaunchCommand(const XdgDesktopEntry& application,
                                                const LaunchEntry& entry, QString* error) {
    if (!application.error.isEmpty()) {
        fail(error, application.error);
        return std::nullopt;
    }
    if (application.execTokens.isEmpty()) {
        fail(error, QStringLiteral("The .desktop entry has no Exec."));
        return std::nullopt;
    }

    for (const QString& argument : entry.arguments) {
        if (!safeArgument(argument)) {
            fail(error, QStringLiteral("An argument contains a shell character."));
            return std::nullopt;
        }
    }

    LaunchCommand command;
    command.program = application.execTokens.constFirst();
    if (command.program.contains(u'%')) {
        fail(error, QStringLiteral("The executable cannot contain field codes."));
        return std::nullopt;
    }
    if (!safeExec(application.execTokens)) {
        fail(error, QStringLiteral("Exec cannot run a shell or pass it a command."));
        return std::nullopt;
    }

    bool fileCodeUsed = false;
    auto fileArgument = [&](QString& value) {
        if (entry.path.isEmpty() || entry.path.contains(QStringLiteral(".."))) {
            fail(error, QStringLiteral("The file path is invalid."));
            return false;
        }
        const QFileInfo info(entry.path);
        if (!info.exists()) {
            fail(error, QStringLiteral("The specified file does not exist."));
            return false;
        }
        value = info.absoluteFilePath();
        return true;
    };
    auto urlArgument = [&](QString& value) {
        if (entry.path.isEmpty() || entry.path.contains(QStringLiteral(".."))) {
            fail(error, QStringLiteral("The URL is invalid."));
            return false;
        }
        const QUrl url(entry.path, QUrl::TolerantMode);
        const QString scheme = url.scheme();
        if (!url.isValid() ||
            (scheme != u"http" && scheme != u"https" && scheme != u"mailto" && scheme != u"file")) {
            fail(error, QStringLiteral("The specified URL is not supported."));
            return false;
        }
        if (scheme == u"file") {
            QString path;
            if (!fileArgument(path)) {
                return false;
            }
            value = QUrl::fromLocalFile(path).toString();
        } else {
            value = url.toString();
        }
        return true;
    };

    for (qsizetype index = 1; index < application.execTokens.size(); ++index) {
        const QString token = application.execTokens.at(index);
        if (token == QStringLiteral("%i")) {
            if (!application.icon.isEmpty()) {
                command.arguments.append(QStringLiteral("--icon"));
                command.arguments.append(application.icon);
            }
            continue;
        }
        if (token == QStringLiteral("%c")) {
            command.arguments.append(application.name.isEmpty() ? application.desktopId
                                                                : application.name);
            continue;
        }
        if (token == QStringLiteral("%k")) {
            if (!application.location.isEmpty()) {
                command.arguments.append(application.location);
            }
            continue;
        }

        QString expanded;
        if (!expandExecToken(token, application, entry, &fileCodeUsed, &expanded, fileArgument,
                             urlArgument, error)) {
            return std::nullopt;
        }
        if (!expanded.isEmpty()) {
            command.arguments.append(expanded);
        }
    }
    command.arguments.append(entry.arguments);

    if (!entry.workingDirectory.isEmpty()) {
        const QFileInfo directory(entry.workingDirectory);
        if (!directory.isDir()) {
            fail(error, QStringLiteral("The specified working directory does not exist."));
            return std::nullopt;
        }
        command.workingDirectory = directory.absoluteFilePath();
    }
    return command;
}
