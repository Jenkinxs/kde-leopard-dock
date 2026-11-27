#pragma once

#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

/**
 * A parsed XDG desktop entry, trimmed down to what a dock needs.
 */
struct DesktopFile {
    QString id;        // file name, e.g. "org.mozilla.firefox.desktop"
    QString path;      // absolute path
    QString name;
    QString icon;      // icon theme name or absolute path
    QString exec;      // raw Exec= value
    QString workDir;   // Path= value
    QString startupWMClass; // StartupWMClass= value
    bool terminal = false;
    bool valid = false;

    struct Action {
        QString id;
        QString name;
        QString exec;
    };
    QVector<Action> actions;

    /** Exec line of the best "new window" desktop action, if one exists. */
    QString newWindowExec() const;

    struct Command {
        QString program;
        QStringList args;
        QString workDir;
        bool terminal = false;
    };

    Command command() const;

    /**
     * Process-name tokens that identify a running instance of this app.
     * All tokens are lowercase, and only sane, non-generic tokens are kept.
     */
    QSet<QString> matchTokens() const;
};

class DesktopFileScanner {
public:
    /** Scan all XDG application dirs (including flatpak exports). */
    static QVector<DesktopFile> scan();
    static DesktopFile parseFile(const QString &path);
};
