#include "desktopfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

#include <algorithm>
#include <utility>

namespace {

const QSet<QString> &genericTokens()
{
    static const QSet<QString> tokens = {
        QStringLiteral("env"), QStringLiteral("sh"), QStringLiteral("bash"), QStringLiteral("dash"),
        QStringLiteral("zsh"), QStringLiteral("python"), QStringLiteral("python3"), QStringLiteral("python3.13"),
        QStringLiteral("java"), QStringLiteral("flatpak"), QStringLiteral("bwrap"), QStringLiteral("node"),
        QStringLiteral("electron"), QStringLiteral("wine"), QStringLiteral("wine64"), QStringLiteral("gtk-launch"),
        QStringLiteral("xdg-open"), QStringLiteral("dbus-run-session"), QStringLiteral("kde-open"),
        QStringLiteral("kde-open6"), QStringLiteral("gio"), QStringLiteral("kioclient"), QStringLiteral("kioclient6"),
        QStringLiteral("systemd-run"), QStringLiteral("setsid"), QStringLiteral("nohup")
    };
    return tokens;
}

void addToken(QSet<QString> &tokens, QString token)
{
    token = token.trimmed().toLower();
    if (token.contains(QLatin1Char('/'))) {
        token = token.section(QLatin1Char('/'), -1);
    }
    if (token.startsWith(QLatin1Char('-'))) {
        return;
    }
    if (token.size() < 2 || token.size() > 128) {
        return;
    }
    if (genericTokens().contains(token)) {
        return;
    }
    tokens.insert(token);
}

QString cleanExecString(const QString &exec)
{
    QString cleaned = exec;
    // `%i` expands to --icon <name>; drop the whole pair, not just the code.
    static const QRegularExpression iconPair(QStringLiteral(R"(\s+--?i(?:con)?(?:=|\s+)%i)"));
    cleaned.remove(iconPair);
    // Remove the remaining field codes (%f %F %u %U %d %D %n %N %i %c %k %v %m).
    static const QRegularExpression fieldCodes(QStringLiteral("%[fFuUdDnNickvm]"));
    cleaned.remove(fieldCodes);
    return cleaned.simplified();
}

QStringList execParts(const QString &exec)
{
    return QProcess::splitCommand(cleanExecString(exec));
}

} // namespace

QString DesktopFile::newWindowExec() const
{
    QString fallback;
    for (const Action &action : actions) {
        if (action.exec.isEmpty()) {
            continue;
        }
        const QString nameKey = (action.id + QLatin1Char(' ') + action.name).toLower();
        QString idKey = action.id.toLower();
        idKey.remove(QLatin1Char('-'));
        idKey.remove(QLatin1Char('_'));
        idKey.remove(QLatin1Char(' '));

        const bool isNewWindow = idKey == QLatin1String("newwindow")
            || nameKey.contains(QLatin1String("new window"));
        if (!isNewWindow) {
            continue;
        }
        if (nameKey.contains(QLatin1String("private"))
            || nameKey.contains(QLatin1String("incognito"))
            || nameKey.contains(QLatin1String("profile"))
            || nameKey.contains(QLatin1String("tab"))) {
            continue;
        }
        if (idKey == QLatin1String("newwindow")) {
            return action.exec;
        }
        if (fallback.isEmpty()) {
            fallback = action.exec;
        }
    }
    return fallback;
}

DesktopFile::Command DesktopFile::command() const
{
    Command cmd;
    cmd.workDir = workDir;
    cmd.terminal = terminal;

    QStringList parts = execParts(exec);
    if (parts.isEmpty()) {
        return cmd;
    }

    QString program = parts.takeFirst();
    // Handle the `env VAR=value program` wrapper commonly used in Exec lines.
    while (QFileInfo(program).fileName() == QLatin1String("env") && !parts.isEmpty()) {
        while (!parts.isEmpty() && parts.first().contains(QLatin1Char('='))) {
            parts.removeFirst();
        }
        if (!parts.isEmpty()) {
            program = parts.takeFirst();
        }
    }
    cmd.program = program;
    cmd.args = parts;
    return cmd;
}

QSet<QString> DesktopFile::matchTokens() const
{
    QSet<QString> tokens;

    const QStringList parts = execParts(exec);
    if (!parts.isEmpty()) {
        QString program = parts.first();
        addToken(tokens, QFileInfo(program).fileName());

        // Look at argument tokens for useful names (flatpak app IDs, scripts).
        for (int i = 1; i < parts.size(); ++i) {
            const QString arg = parts.at(i);
            if (arg.startsWith(QLatin1Char('-'))) {
                continue;
            }
            if (arg.contains(QLatin1Char('.')) && !arg.contains(QLatin1Char('/'))) {
                addToken(tokens, arg);
                addToken(tokens, arg.section(QLatin1Char('.'), -1));
            }
            if (arg.endsWith(QLatin1String(".py")) || arg.endsWith(QLatin1String(".sh"))) {
                const QString base = QFileInfo(arg).fileName();
                addToken(tokens, base);
                addToken(tokens, QFileInfo(base).completeBaseName());
            }
        }

        // `flatpak run org.example.App` needs special care.
        if (QFileInfo(program).fileName() == QLatin1String("flatpak")) {
            for (int i = 1; i < parts.size(); ++i) {
                if (parts.at(i) == QLatin1String("run") && i + 1 < parts.size()) {
                    addToken(tokens, parts.at(i + 1));
                    addToken(tokens, parts.at(i + 1).section(QLatin1Char('.'), -1));
                }
            }
        }

        static const QHash<QString, QStringList> aliases = {
            {QStringLiteral("libreoffice"), {QStringLiteral("soffice"), QStringLiteral("soffice.bin")}},
            {QStringLiteral("firefox"), {QStringLiteral("firefox-bin")}},
            {QStringLiteral("google-chrome"), {QStringLiteral("chrome")}},
            {QStringLiteral("chromium"), {QStringLiteral("chromium-browser")}},
            {QStringLiteral("microsoft-edge"), {QStringLiteral("msedge")}},
            {QStringLiteral("code"), {QStringLiteral("code-insiders")}},
        };
        const auto alias = aliases.constFind(QFileInfo(program).fileName());
        if (alias != aliases.constEnd()) {
            for (const QString &extra : alias.value()) {
                addToken(tokens, extra);
            }
        }
    }

    QString idBase = id;
    if (idBase.endsWith(QLatin1String(".desktop"))) {
        idBase.chop(8);
    }
    addToken(tokens, idBase);
    addToken(tokens, idBase.section(QLatin1Char('.'), -1));

    return tokens;
}

DesktopFile DesktopFileScanner::parseFile(const QString &path)
{
    DesktopFile df;
    df.path = path;
    df.id = QFileInfo(path).fileName();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return df;
    }

    bool inMainGroup = false;
    QString currentActionId;
    QString actionsValue;
    QVector<DesktopFile::Action> parsedActions;
    QHash<QString, int> actionIndex;
    bool noDisplay = false;
    bool hidden = false;
    bool typeApplication = false;
    QString onlyShowIn;
    QString notShowIn;

    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (trimmed.startsWith(QLatin1Char('[')) && trimmed.endsWith(QLatin1Char(']'))) {
            inMainGroup = trimmed == QLatin1String("[Desktop Entry]");
            currentActionId.clear();
            const QString actionPrefix = QStringLiteral("[Desktop Action ");
            if (trimmed.startsWith(actionPrefix)) {
                currentActionId = trimmed.mid(actionPrefix.size(), trimmed.size() - actionPrefix.size() - 1).trimmed();
                if (!currentActionId.isEmpty() && !actionIndex.contains(currentActionId)) {
                    DesktopFile::Action action;
                    action.id = currentActionId;
                    actionIndex.insert(currentActionId, parsedActions.size());
                    parsedActions.append(action);
                }
            }
            continue;
        }

        const int eq = trimmed.indexOf(QLatin1Char('='));
        if (eq <= 0) {
            continue;
        }
        const QString key = trimmed.left(eq).trimmed();
        const QString value = trimmed.mid(eq + 1).trimmed();

        // Ignore localized keys such as Name[de].
        if (key.contains(QLatin1Char('['))) {
            continue;
        }

        if (!inMainGroup && !currentActionId.isEmpty()) {
            const auto it = actionIndex.constFind(currentActionId);
            if (it != actionIndex.constEnd()) {
                DesktopFile::Action &action = parsedActions[it.value()];
                if (key == QLatin1String("Name")) {
                    action.name = value;
                } else if (key == QLatin1String("Exec")) {
                    action.exec = value;
                }
            }
            continue;
        }
        if (!inMainGroup) {
            continue;
        }

        if (key == QLatin1String("Name")) {
            df.name = value;
        } else if (key == QLatin1String("Icon")) {
            df.icon = value;
        } else if (key == QLatin1String("Exec")) {
            df.exec = value;
        } else if (key == QLatin1String("Path")) {
            df.workDir = value;
        } else if (key == QLatin1String("StartupWMClass")) {
            df.startupWMClass = value;
        } else if (key == QLatin1String("Terminal")) {
            df.terminal = value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
        } else if (key == QLatin1String("NoDisplay")) {
            noDisplay = value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
        } else if (key == QLatin1String("Hidden")) {
            hidden = value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
        } else if (key == QLatin1String("Type")) {
            typeApplication = value == QLatin1String("Application");
        } else if (key == QLatin1String("OnlyShowIn")) {
            onlyShowIn = value;
        } else if (key == QLatin1String("NotShowIn")) {
            notShowIn = value;
        } else if (key == QLatin1String("Actions")) {
            actionsValue = value;
        }
    }

    const QStringList declaredActions = actionsValue.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &actionId : declaredActions) {
        const auto it = actionIndex.constFind(actionId);
        if (it != actionIndex.constEnd() && !parsedActions.at(it.value()).exec.isEmpty()) {
            df.actions.append(parsedActions.at(it.value()));
        }
    }

    if (df.name.isEmpty() || df.exec.isEmpty() || noDisplay || hidden) {
        return df;
    }
    if (!typeApplication) {
        return df;
    }
    if (!onlyShowIn.isEmpty()) {
        const QStringList desktops = onlyShowIn.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        if (!desktops.contains(QLatin1String("KDE"))) {
            return df;
        }
    }
    if (!notShowIn.isEmpty()) {
        const QStringList desktops = notShowIn.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        if (desktops.contains(QLatin1String("KDE"))) {
            return df;
        }
    }
    if (df.icon.isEmpty()) {
        df.icon = QStringLiteral("application-x-executable");
    }

    df.valid = true;
    return df;
}

QVector<DesktopFile> DesktopFileScanner::scan()
{
    QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);

    const QStringList extraDirs = {
        QStringLiteral("/var/lib/flatpak/exports/share/applications"),
        QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share/applications"),
    };
    for (const QString &dir : extraDirs) {
        if (!dirs.contains(dir) && QFileInfo::exists(dir)) {
            dirs.append(dir);
        }
    }

    QSet<QString> seenIds;
    QVector<DesktopFile> entries;

    for (const QString &dirPath : std::as_const(dirs)) {
        QDir dir(dirPath);
        if (!dir.exists()) {
            continue;
        }
        const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.desktop")},
                                                      QDir::Files | QDir::Readable,
                                                      QDir::Name);
        for (const QFileInfo &fileInfo : files) {
            const QString id = fileInfo.fileName();
            if (seenIds.contains(id)) {
                continue;
            }
            const DesktopFile df = parseFile(fileInfo.absoluteFilePath());
            if (!df.valid) {
                continue;
            }
            seenIds.insert(id);
            entries.append(df);
        }
    }

    std::sort(entries.begin(), entries.end(), [](const DesktopFile &a, const DesktopFile &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });

    return entries;
}
