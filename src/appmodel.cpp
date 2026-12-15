#include "appmodel.h"

#include "dockconfig.h"
#include "processlauncher.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusUnixFileDescriptor>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

#include <csignal>
#include <unistd.h>

#include <memory>
#include <utility>

namespace {

const QSet<QString> &genericProcessTokens()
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

void addProcessToken(QSet<QString> &tokens, QString token)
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
    if (genericProcessTokens().contains(token)) {
        return;
    }
    tokens.insert(token);
}

QVariant innerVariant(const QVariant &value)
{
    if (value.userType() == qMetaTypeId<QDBusVariant>()) {
        return value.value<QDBusVariant>().variant();
    }
    return value;
}

bool variantToBool(const QVariant &value)
{
    return innerVariant(value).toBool();
}

void considerProcessArgument(QSet<QString> &tokens, const QString &raw)
{
    const QString value = raw.trimmed();
    if (value.isEmpty()) {
        return;
    }
    addProcessToken(tokens, value);
    if (value.contains(QLatin1Char('.')) && !value.contains(QLatin1Char('/'))) {
        addProcessToken(tokens, value.section(QLatin1Char('.'), -1));
    }
}

} // namespace

AllAppsModel::AllAppsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void AllAppsModel::setEntries(const QVector<DesktopFile> &entries)
{
    beginResetModel();
    m_entries = entries;
    endResetModel();
}

const DesktopFile *AllAppsModel::findById(const QString &desktopId) const
{
    for (const DesktopFile &entry : m_entries) {
        if (entry.id == desktopId) {
            return &entry;
        }
    }
    return nullptr;
}

int AllAppsModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_entries.size();
}

QVariant AllAppsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
        return {};
    }
    const DesktopFile &entry = m_entries.at(index.row());
    switch (role) {
    case NameRole:
        return entry.name;
    case IconRole:
        return entry.icon;
    case DesktopIdRole:
        return entry.id;
    default:
        return {};
    }
}

QHash<int, QByteArray> AllAppsModel::roleNames() const
{
    return {
        {NameRole, QByteArrayLiteral("name")},
        {IconRole, QByteArrayLiteral("iconName")},
        {DesktopIdRole, QByteArrayLiteral("desktopId")},
    };
}

AllAppsFilterModel::AllAppsFilterModel(AllAppsModel *source, AppModel *appModel, QObject *parent)
    : QSortFilterProxyModel(parent)
    , m_appModel(appModel)
{
    setSourceModel(source);
    setDynamicSortFilter(true);
}

void AllAppsFilterModel::setQuery(const QString &query)
{
    if (query == m_query) {
        return;
    }
    m_query = query;
    invalidateFilter();
    Q_EMIT queryChanged();
}

bool AllAppsFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    if (!idx.isValid()) {
        return false;
    }
    const QString desktopId = idx.data(AllAppsModel::DesktopIdRole).toString();
    if (m_appModel->isPinned(desktopId)) {
        return false;
    }
    if (m_query.isEmpty()) {
        return true;
    }
    const QString name = idx.data(AllAppsModel::NameRole).toString();
    return name.contains(m_query, Qt::CaseInsensitive);
}

AppModel::AppModel(DockConfig *config, QObject *parent)
    : QAbstractListModel(parent)
    , m_config(config)
    , m_allApps(new AllAppsModel(this))
    , m_filter(new AllAppsFilterModel(m_allApps, this, this))
{
    m_allApps->setEntries(DesktopFileScanner::scan());
    for (const DesktopFile &df : m_allApps->entries()) {
        m_allTokens.insert(df.id, df.matchTokens());
    }

    connect(this, &AppModel::pinnedChanged, m_filter, &AllAppsFilterModel::refresh);

    loadDock();

    m_processTimer.setInterval(1200);
    connect(&m_processTimer, &QTimer::timeout, this, &AppModel::refreshProcesses);
    m_processTimer.start();
    refreshProcesses();
}

int AppModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_apps.size();
}

QVariant AppModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_apps.size()) {
        return {};
    }
    const App &app = m_apps.at(index.row());
    switch (role) {
    case NameRole:
        return app.desktop.name;
    case IconRole:
        return iconFor(app.desktop);
    case DesktopIdRole:
        return app.desktop.id;
    case RunningRole:
        return app.running;
    case LaunchingRole:
        return app.launching;
    case PinnedRole:
        return app.pinned;
    default:
        return {};
    }
}

QHash<int, QByteArray> AppModel::roleNames() const
{
    return {
        {NameRole, QByteArrayLiteral("name")},
        {IconRole, QByteArrayLiteral("iconName")},
        {DesktopIdRole, QByteArrayLiteral("desktopId")},
        {RunningRole, QByteArrayLiteral("running")},
        {LaunchingRole, QByteArrayLiteral("launching")},
        {PinnedRole, QByteArrayLiteral("pinned")},
    };
}

QString AppModel::iconFor(const DesktopFile &desktop) const
{
    const QString custom = m_config->customIcon(desktop.id);
    if (!custom.isEmpty()) {
        return QUrl::fromLocalFile(custom).toString();
    }
    return desktop.icon;
}

QStringList AppModel::hiddenApps() const
{
    return m_config->hiddenApps();
}

bool AppModel::isHidden(const QString &desktopId) const
{
    return m_config->hiddenApps().contains(desktopId);
}

bool AppModel::hasCustomIcon(const QString &desktopId) const
{
    return !m_config->customIcon(desktopId).isEmpty();
}

void AppModel::setCustomIcon(const QString &desktopId, const QUrl &iconUrl)
{
    if (!iconUrl.isLocalFile()) {
        return;
    }
    const QString path = iconUrl.toLocalFile();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return;
    }
    m_config->setCustomIcon(desktopId, path);
    const int row = indexOfId(desktopId);
    if (row >= 0) {
        Q_EMIT dataChanged(index(row), index(row), {IconRole});
    }
}

void AppModel::resetCustomIcon(const QString &desktopId)
{
    m_config->clearCustomIcon(desktopId);
    const int row = indexOfId(desktopId);
    if (row >= 0) {
        Q_EMIT dataChanged(index(row), index(row), {IconRole});
    }
}

void AppModel::hideApp(const QString &desktopId)
{
    QStringList hidden = m_config->hiddenApps();
    if (!hidden.contains(desktopId)) {
        hidden.append(desktopId);
        m_config->setHiddenApps(hidden);
    }

    const int row = indexOfId(desktopId);
    bool removedPinned = false;
    if (row >= 0) {
        removedPinned = m_apps.at(row).pinned;
        beginRemoveRows(QModelIndex(), row, row);
        m_launchPids.remove(desktopId);
        m_apps.removeAt(row);
        endRemoveRows();
        Q_EMIT countChanged();
        updateAnyLaunching();
    }
    if (removedPinned) {
        Q_EMIT pinnedChanged();
    }
    Q_EMIT hiddenAppsChanged();
}

void AppModel::unhideApp(const QString &desktopId)
{
    QStringList hidden = m_config->hiddenApps();
    if (hidden.removeAll(desktopId) > 0) {
        m_config->setHiddenApps(hidden);
        Q_EMIT hiddenAppsChanged();
        loadDock();
        refreshProcesses();
    }
}

QString AppModel::appNameForId(const QString &desktopId) const
{
    if (const DesktopFile *entry = m_allApps->findById(desktopId)) {
        return entry->name;
    }
    return desktopId;
}

void AppModel::loadDock()
{
    beginResetModel();
    m_apps.clear();
    m_launchPids.clear();

    QStringList ids = m_config->pinnedApps();
    QStringList accepted;
    QSet<QString> seen;
    const QStringList hidden = m_config->hiddenApps();

    auto attempt = [&](const QStringList &candidateIds) {
        for (const QString &id : candidateIds) {
            if (seen.contains(id)) {
                continue;
            }
            const DesktopFile *df = m_allApps->findById(id);
            if (!df) {
                continue;
            }
            seen.insert(id);
            accepted.append(id);
            if (hidden.contains(id)) {
                continue;
            }
            App app;
            app.desktop = *df;
            app.tokens = m_allTokens.value(df->id, df->matchTokens());
            app.pinned = true;
            m_apps.append(app);
        }
    };

    attempt(ids);
    if (accepted.isEmpty()) {
        attempt(defaultIds());
    }
    if (accepted.isEmpty()) {
        QStringList fallback;
        for (const DesktopFile &entry : m_allApps->entries()) {
            if (fallback.size() >= 6) {
                break;
            }
            fallback.append(entry.id);
        }
        attempt(fallback);
    }

    endResetModel();

    if (accepted != m_config->pinnedApps()) {
        m_config->setPinnedApps(accepted);
    }
    m_anyLaunching = false;
    Q_EMIT countChanged();
    Q_EMIT anyLaunchingChanged();
    Q_EMIT pinnedChanged();
}

QStringList AppModel::defaultIds() const
{
    static const QStringList preferred = {
        QStringLiteral("org.mozilla.firefox.desktop"),
        QStringLiteral("firefox.desktop"),
        QStringLiteral("org.kde.dolphin.desktop"),
        QStringLiteral("dolphin.desktop"),
        QStringLiteral("org.kde.konsole.desktop"),
        QStringLiteral("konsole.desktop"),
        QStringLiteral("org.kde.kate.desktop"),
        QStringLiteral("kate.desktop"),
        QStringLiteral("org.kde.gwenview.desktop"),
        QStringLiteral("gwenview.desktop"),
        QStringLiteral("org.kde.spectacle.desktop"),
        QStringLiteral("spectacle.desktop"),
        QStringLiteral("libreoffice-writer.desktop"),
        QStringLiteral("org.kde.discover.desktop"),
        QStringLiteral("systemsettings.desktop"),
        QStringLiteral("kdesystemsettings.desktop"),
        QStringLiteral("org.videolan.VLC.desktop"),
        QStringLiteral("vlc.desktop"),
        QStringLiteral("waterfox.desktop"),
        QStringLiteral("google-chrome.desktop"),
        QStringLiteral("chromium.desktop"),
        QStringLiteral("org.chromium.Chromium.desktop"),
        QStringLiteral("org.onlyoffice.desktopeditors.desktop"),
    };

    QStringList result;
    QSet<QString> names;
    for (const QString &id : preferred) {
        if (result.size() >= 8) {
            break;
        }
        const DesktopFile *df = m_allApps->findById(id);
        if (!df) {
            continue;
        }
        const QString nameKey = df->name.toLower();
        if (names.contains(nameKey)) {
            continue;
        }
        names.insert(nameKey);
        result.append(id);
    }
    return result;
}

QStringList AppModel::currentIds() const
{
    QStringList ids;
    ids.reserve(m_apps.size());
    for (const App &app : m_apps) {
        if (app.pinned) {
            ids.append(app.desktop.id);
        }
    }
    return ids;
}

int AppModel::indexOfId(const QString &desktopId) const
{
    for (int i = 0; i < m_apps.size(); ++i) {
        if (m_apps.at(i).desktop.id == desktopId) {
            return i;
        }
    }
    return -1;
}

void AppModel::persist()
{
    m_config->setPinnedApps(currentIds());
    Q_EMIT pinnedChanged();
}

void AppModel::addApp(const QString &desktopId)
{
    QStringList hidden = m_config->hiddenApps();
    if (hidden.removeAll(desktopId) > 0) {
        m_config->setHiddenApps(hidden);
        Q_EMIT hiddenAppsChanged();
    }

    const int existing = indexOfId(desktopId);
    if (existing >= 0) {
        App &app = m_apps[existing];
        if (app.pinned) {
            return;
        }
        app.pinned = true;
        Q_EMIT dataChanged(index(existing), index(existing), {PinnedRole});
        persist();
        return;
    }

    if (m_config->pinnedApps().contains(desktopId)) {
        // It is pinned already but was hidden; reloading will show it again.
        loadDock();
        return;
    }

    const DesktopFile *df = m_allApps->findById(desktopId);
    if (!df) {
        return;
    }

    const int row = m_apps.size();
    beginInsertRows(QModelIndex(), row, row);
    App app;
    app.desktop = *df;
    app.tokens = m_allTokens.value(df->id, df->matchTokens());
    app.pinned = true;
    m_apps.append(app);
    endInsertRows();

    persist();
    Q_EMIT countChanged();
    refreshProcesses();
}

void AppModel::removeApp(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    App &app = m_apps[row];
    if (!app.pinned) {
        return;
    }

    if (app.running || app.launching) {
        // Removing a running app from the dock lets it stay visible until it
        // quits, just like an unpinned application.
        app.pinned = false;
        app.missingRefreshCount = 0;
        Q_EMIT dataChanged(index(row), index(row), {PinnedRole});
        persist();
        return;
    }

    beginRemoveRows(QModelIndex(), row, row);
    m_launchPids.remove(desktopId);
    m_apps.removeAt(row);
    endRemoveRows();

    persist();
    Q_EMIT countChanged();
    updateAnyLaunching();
}

void AppModel::resetDefaults()
{
    m_config->setPinnedApps({});
    loadDock();
    refreshProcesses();
}

bool AppModel::isPinned(const QString &desktopId) const
{
    const int row = indexOfId(desktopId);
    return row >= 0 && m_apps.at(row).pinned;
}

bool AppModel::isPinnedAt(int row) const
{
    return row >= 0 && row < m_apps.size() && m_apps.at(row).pinned;
}

QString AppModel::activationPattern(const DesktopFile &desktop) const
{
    QStringList candidates;

    auto add = [&candidates](QString value) {
        value = value.trimmed();
        if (!value.isEmpty()) {
            candidates.append(value);
        }
    };

    add(desktop.startupWMClass);
    QString idBase = desktop.id;
    if (idBase.endsWith(QLatin1String(".desktop"))) {
        idBase.chop(8);
    }
    add(idBase);
    add(desktop.id);
    add(idBase.section(QLatin1Char('.'), -1));

    const DesktopFile::Command command = desktop.command();
    const QString program = QFileInfo(command.program).fileName();
    static const QSet<QString> genericPrograms = {
        QStringLiteral("flatpak"), QStringLiteral("env"), QStringLiteral("sh"),
        QStringLiteral("bash"), QStringLiteral("python"), QStringLiteral("python3"),
        QStringLiteral("bwrap"), QStringLiteral("gio"), QStringLiteral("xdg-open"),
        QStringLiteral("kioclient"), QStringLiteral("kioclient6"),
        QStringLiteral("systemd-run"), QStringLiteral("dbus-run-session"),
        QStringLiteral("node"), QStringLiteral("electron")
    };
    if (!program.isEmpty() && !genericPrograms.contains(program.toLower())) {
        add(program);
    }

    QStringList escaped;
    QSet<QString> seen;
    for (const QString &candidate : std::as_const(candidates)) {
        const QString key = candidate.toLower();
        if (seen.contains(key)) {
            continue;
        }
        seen.insert(key);
        escaped.append(QRegularExpression::escape(candidate));
    }
    return escaped.join(QLatin1Char('|'));
}

bool AppModel::runKdotool(const QStringList &arguments,
                          const std::function<void(bool, const QString &)> &callback)
{
    const QString kdotool = QStandardPaths::findExecutable(QStringLiteral("kdotool"));
    if (kdotool.isEmpty()) {
        return false;
    }

    auto *process = new QProcess(this);
    auto done = std::make_shared<bool>(false);
    auto finish = [process, callback, done](bool found, const QString &output) {
        if (*done) {
            return;
        }
        *done = true;
        process->deleteLater();
        callback(found, output);
    };

    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [process, finish](int exitCode, QProcess::ExitStatus status) {
        const QString output = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
        finish(status == QProcess::NormalExit && exitCode == 0 && !output.isEmpty(), output);
    });
    connect(process, &QProcess::errorOccurred, this,
            [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finish(false, QString());
        }
    });

    auto *timeout = new QTimer(process);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, this, [process, finish]() {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
        } else {
            finish(false, QString());
        }
    });
    timeout->start(1800);

    process->setProgram(kdotool);
    process->setArguments(arguments);
    process->start();
    return true;
}

bool AppModel::tryActivateExistingWindow(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return false;
    }
    const QString pattern = activationPattern(m_apps.at(row).desktop);
    if (pattern.isEmpty()) {
        return false;
    }

    return runKdotool(
        {QStringLiteral("search"), QStringLiteral("--class"), pattern,
         QStringLiteral("getwindowid"), QStringLiteral("windowactivate")},
        [this, desktopId](bool found, const QString &) {
            if (!found) {
                launchAppNow(desktopId);
            }
        });
}

void AppModel::launchApp(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    const App &app = m_apps.at(row);
    if (app.launching) {
        return;
    }

    if (app.running && tryActivateExistingWindow(desktopId)) {
        return;
    }
    launchAppNow(desktopId);
}

void AppModel::launchAppNow(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    const App &app = m_apps.at(row);
    if (app.launching) {
        return;
    }
    launchCommand(desktopId, app.desktop.command());
}

void AppModel::launchCommand(const QString &desktopId, const DesktopFile::Command &cmd)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    App &app = m_apps[row];
    if (app.launching) {
        return;
    }
    if (cmd.program.isEmpty()) {
        return;
    }

    QString program = cmd.program;
    QStringList args = cmd.args;
    if (!program.contains(QLatin1Char('/'))) {
        const QString resolved = QStandardPaths::findExecutable(program);
        if (resolved.isEmpty()) {
            qWarning("leopard-dock: could not find executable '%s' for %s",
                     qPrintable(program), qPrintable(app.desktop.name));
            return;
        }
        program = resolved;
    }

    if (cmd.terminal) {
        const QString konsole = QStandardPaths::findExecutable(QStringLiteral("konsole"));
        if (konsole.isEmpty()) {
            qWarning("leopard-dock: terminal app %s needs konsole", qPrintable(app.desktop.name));
            return;
        }
        args.prepend(program);
        args.prepend(QStringLiteral("-e"));
        program = konsole;
    }

    QString workDir = cmd.workDir;
    if (workDir.isEmpty() || !QDir(workDir).exists()) {
        workDir = QDir::homePath();
    }

    qint64 pid = 0;
    if (!ProcessLauncher::startDetached(program, args, workDir, &pid)) {
        qWarning("leopard-dock: failed to launch %s", qPrintable(app.desktop.name));
        return;
    }

    app.launchStartedMs = QDateTime::currentMSecsSinceEpoch();
    app.launchPid = pid;
    app.launching = true;
    m_launchPids.insert(desktopId, pid);

    Q_EMIT dataChanged(index(row), index(row), {LaunchingRole});
    updateAnyLaunching();
    scheduleRefresh(350);
}

bool AppModel::tryToggleMinimizeExistingWindow(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return false;
    }
    const QString pattern = activationPattern(m_apps.at(row).desktop);
    if (pattern.isEmpty()) {
        return false;
    }

    return runKdotool(
        {QStringLiteral("search"), QStringLiteral("--class"), pattern,
         QStringLiteral("getwindowid"), QStringLiteral("%@")},
        [this, desktopId](bool found, const QString &output) {
            if (!found || output.isEmpty()) {
                launchAppNow(desktopId);
                return;
            }

            QStringList windowIds;
            const QStringList lines = output.split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                const QString id = line.trimmed();
                if (id.startsWith(QLatin1Char('{')) && !windowIds.contains(id)) {
                    windowIds.append(id);
                }
            }
            if (windowIds.isEmpty()) {
                launchAppNow(desktopId);
                return;
            }

            runKdotool(
                {QStringLiteral("getactivewindow"), QStringLiteral("getwindowid")},
                [this, desktopId, windowIds](bool, const QString &activeOutput) {
                    const QString activeId = activeOutput.split(QLatin1Char('\n')).first().trimmed();
                    auto remaining = std::make_shared<int>(windowIds.size());
                    auto minimizedById = std::make_shared<QHash<QString, bool>>();

                    for (const QString &windowId : std::as_const(windowIds)) {
                        QDBusMessage message = QDBusMessage::createMethodCall(
                            QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
                            QStringLiteral("org.kde.KWin"), QStringLiteral("getWindowInfo"));
                        message << windowId;
                        auto *watcher = new QDBusPendingCallWatcher(
                            QDBusConnection::sessionBus().asyncCall(message, 700), this);
                        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                                [this, windowId, activeId, windowIds, remaining, minimizedById, desktopId]
                                (QDBusPendingCallWatcher *call) {
                            call->deleteLater();

                            bool minimized = false;
                            const QDBusMessage reply = call->reply();
                            if (!call->isError() && reply.type() == QDBusMessage::ReplyMessage
                                && !reply.arguments().isEmpty()) {
                                const QVariant argument = reply.arguments().constFirst();
                                QVariantMap info;
                                if (argument.canConvert<QDBusArgument>()) {
                                    QDBusArgument dbusArgument = argument.value<QDBusArgument>();
                                    dbusArgument >> info;
                                } else {
                                    info = argument.toMap();
                                }
                                minimized = variantToBool(info.value(QStringLiteral("minimized")));
                            }
                            minimizedById->insert(windowId, minimized);

                            if (--*remaining > 0) {
                                return;
                            }

                            QString target;
                            if (!activeId.isEmpty() && windowIds.contains(activeId)) {
                                target = activeId;
                            }
                            if (target.isEmpty()) {
                                for (const QString &id : std::as_const(windowIds)) {
                                    if (!minimizedById->value(id, false)) {
                                        target = id;
                                        break;
                                    }
                                }
                            }
                            if (target.isEmpty()) {
                                target = windowIds.first();
                            }

                            if (minimizedById->value(target, false)) {
                                // Restore, raise and focus so the window is on top again.
                                runKdotool(
                                    {QStringLiteral("windowstate"), QStringLiteral("--remove"),
                                     QStringLiteral("minimized"), target,
                                     QStringLiteral("windowraise"), target,
                                     QStringLiteral("windowactivate"), target},
                                    [](bool, const QString &) {});
                            } else {
                                runKdotool(
                                    {QStringLiteral("windowstate"), QStringLiteral("--add"),
                                     QStringLiteral("minimized"), target},
                                    [](bool, const QString &) {});
                            }
                        });
                    }
                });
        });
}

bool AppModel::tryCloseAllWindows(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return false;
    }
    const QString pattern = activationPattern(m_apps.at(row).desktop);
    if (pattern.isEmpty()) {
        return false;
    }

    return runKdotool(
        {QStringLiteral("search"), QStringLiteral("--class"), pattern,
         QStringLiteral("getwindowid"), QStringLiteral("%@"),
         QStringLiteral("windowclose"), QStringLiteral("%@")},
        [this, desktopId](bool found, const QString &) {
            if (!found) {
                quitApp(desktopId);
            }
        });
}


void AppModel::requestWindows(const QString &desktopId, bool forcePreviews)
{
    const int generation = ++m_windowRequestGeneration;
    const int row = indexOfId(desktopId);
    if (row < 0) {
        Q_EMIT windowsReady(desktopId, {});
        return;
    }
    const QString pattern = activationPattern(m_apps.at(row).desktop);
    if (pattern.isEmpty()) {
        Q_EMIT windowsReady(desktopId, {});
        return;
    }

    const bool started = runKdotool(
        {QStringLiteral("search"), QStringLiteral("--class"), pattern,
         QStringLiteral("getwindowid"), QStringLiteral("%@")},
        [this, desktopId, generation, forcePreviews](bool, const QString &output) {
            if (generation != m_windowRequestGeneration) {
                return;
            }
            QStringList windowIds;
            const QStringList lines = output.split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                const QString id = line.trimmed();
                if (id.startsWith(QLatin1Char('{')) && !windowIds.contains(id)) {
                    windowIds.append(id);
                }
            }
            if (windowIds.isEmpty()) {
                Q_EMIT windowsReady(desktopId, {});
                return;
            }

            if (!runKdotool(
                    {QStringLiteral("getactivewindow"), QStringLiteral("getwindowid")},
                    [this, desktopId, generation, forcePreviews, windowIds]
                    (bool, const QString &activeOutput) {
                if (generation != m_windowRequestGeneration) {
                    return;
                }
                const QString activeId = activeOutput.split(QLatin1Char('\n')).first().trimmed();
                m_windowThumbDir = std::make_unique<QTemporaryDir>(
                    QDir::tempPath() + QStringLiteral("/leopard-dock-windows-XXXXXX"));

                auto remaining = std::make_shared<int>(windowIds.size());
                auto results = std::make_shared<QVector<QVariantMap>>(windowIds.size());

                auto emitResults = [this, desktopId, generation, results]() {
                    if (generation != m_windowRequestGeneration) {
                        return;
                    }
                    QVariantList windows;
                    for (const QVariantMap &window : *results) {
                        if (!window.isEmpty()) {
                            windows.append(window);
                        }
                    }
                    Q_EMIT windowsReady(desktopId, windows);
                };

                auto finishInfo = [this, generation, forcePreviews, remaining, results, emitResults]() {
                    if (--(*remaining) > 0) {
                        return;
                    }
                    if (generation != m_windowRequestGeneration) {
                        return;
                    }

                    int validCount = 0;
                    QVector<int> previewIndexes;
                    for (int i = 0; i < results->size(); ++i) {
                        const QVariantMap &window = results->at(i);
                        if (window.isEmpty()) {
                            continue;
                        }
                        ++validCount;
                        if (!window.value(QStringLiteral("minimized")).toBool()) {
                            previewIndexes.append(i);
                        }
                    }

                    const bool wantPreviews = forcePreviews || validCount > 1;
                    if (!wantPreviews || previewIndexes.isEmpty()
                        || !m_windowThumbDir || !m_windowThumbDir->isValid()) {
                        emitResults();
                        return;
                    }

                    auto capturesRemaining = std::make_shared<int>(previewIndexes.size());
                    for (int index : previewIndexes) {
                        const QString windowId = results->at(index).value(QStringLiteral("id")).toString();
                        const QString path = m_windowThumbDir->filePath(
                            QStringLiteral("window-%1.png").arg(index));
                        captureWindowThumbnail(windowId, path,
                            [this, index, path, generation, results, capturesRemaining, emitResults]
                            (const QString &savedPath) {
                            if (generation == m_windowRequestGeneration && !savedPath.isEmpty()) {
                                QVariantMap entry = results->at(index);
                                entry.insert(QStringLiteral("thumbnail"),
                                             QUrl::fromLocalFile(savedPath).toString());
                                (*results)[index] = entry;
                            }
                            if (--(*capturesRemaining) == 0) {
                                emitResults();
                            }
                        });
                    }
                };

                for (int index = 0; index < windowIds.size(); ++index) {
                    const QString windowId = windowIds.at(index);
                    QDBusMessage message = QDBusMessage::createMethodCall(
                        QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
                        QStringLiteral("org.kde.KWin"), QStringLiteral("getWindowInfo"));
                    message << windowId;
                    auto *watcher = new QDBusPendingCallWatcher(
                        QDBusConnection::sessionBus().asyncCall(message, 800), this);
                    connect(watcher, &QDBusPendingCallWatcher::finished, this,
                            [this, windowId, index, activeId, generation, results, finishInfo]
                            (QDBusPendingCallWatcher *call) {
                        call->deleteLater();
                        if (generation != m_windowRequestGeneration) {
                            finishInfo();
                            return;
                        }

                        const QDBusMessage reply = call->reply();
                        if (call->isError() || reply.type() != QDBusMessage::ReplyMessage
                            || reply.arguments().isEmpty()) {
                            finishInfo();
                            return;
                        }

                        const QVariant argument = reply.arguments().constFirst();
                        QVariantMap info;
                        if (argument.canConvert<QDBusArgument>()) {
                            QDBusArgument dbusArgument = argument.value<QDBusArgument>();
                            dbusArgument >> info;
                        } else {
                            info = argument.toMap();
                        }

                        const int type = innerVariant(info.value(QStringLiteral("type"))).toInt();
                        const bool skipTaskbar = innerVariant(info.value(QStringLiteral("skipTaskbar"))).toBool();
                        const qint64 pid = innerVariant(info.value(QStringLiteral("pid"))).toLongLong();
                        const QString resourceClass = innerVariant(info.value(QStringLiteral("resourceClass"))).toString();
                        const bool isDock = pid == QCoreApplication::applicationPid()
                            || resourceClass.contains(QLatin1String("leopard-dock"), Qt::CaseInsensitive);
                        if (isDock || skipTaskbar || type != 0) {
                            finishInfo();
                            return;
                        }

                        QString title = innerVariant(info.value(QStringLiteral("caption"))).toString().trimmed();
                        if (title.isEmpty()) {
                            title = innerVariant(info.value(QStringLiteral("name"))).toString().trimmed();
                        }
                        if (title.isEmpty()) {
                            title = tr("Untitled Window");
                        }

                        const bool minimized =
                            innerVariant(info.value(QStringLiteral("minimized"))).toBool();
                        QVariantMap window;
                        window.insert(QStringLiteral("id"), windowId);
                        window.insert(QStringLiteral("title"), title);
                        window.insert(QStringLiteral("minimized"), minimized);
                        window.insert(QStringLiteral("active"), windowId == activeId);
                        window.insert(QStringLiteral("thumbnail"), QString());
                        (*results)[index] = window;
                        finishInfo();
                    });
                }
            })) {
                Q_EMIT windowsReady(desktopId, {});
            }
        });
    if (!started) {
        Q_EMIT windowsReady(desktopId, {});
    }
}

void AppModel::captureWindowThumbnail(const QString &windowId, const QString &outputPath,
                                      const std::function<void(const QString &)> &callback)
{
    int fds[2];
    if (::pipe(fds) != 0) {
        callback(QString());
        return;
    }
    const int readFd = fds[0];
    const int writeFd = fds[1];

    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"), QStringLiteral("/org/kde/KWin/ScreenShot2"),
        QStringLiteral("org.kde.KWin.ScreenShot2"), QStringLiteral("CaptureWindow"));
    QVariantMap options;
    options.insert(QStringLiteral("include-shadow"), false);
    options.insert(QStringLiteral("include-cursor"), false);
    options.insert(QStringLiteral("native-resolution"), false);
    message << windowId << options << QVariant::fromValue(QDBusUnixFileDescriptor(writeFd));

    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(message, 1500), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [readFd, writeFd, outputPath, callback](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        ::close(writeFd);
        QString savedPath;
        const QDBusMessage reply = call->reply();
        if (!call->isError() && reply.type() == QDBusMessage::ReplyMessage
            && !reply.arguments().isEmpty()) {
            const QVariant argument = reply.arguments().constFirst();
            QVariantMap meta;
            if (argument.canConvert<QDBusArgument>()) {
                QDBusArgument dbusArgument = argument.value<QDBusArgument>();
                dbusArgument >> meta;
            } else {
                meta = argument.toMap();
            }
            const int width = meta.value(QStringLiteral("width")).toInt();
            const int height = meta.value(QStringLiteral("height")).toInt();
            const int stride = meta.value(QStringLiteral("stride"), width * 4).toInt();
            const int format = meta.value(QStringLiteral("format"),
                                          int(QImage::Format_ARGB32_Premultiplied)).toInt();
            const qint64 needed = qint64(stride) * height;
            if (width > 0 && height > 0 && stride > 0 && needed > 0) {
                QByteArray data;
                data.resize(int(needed));
                qint64 total = 0;
                while (total < needed) {
                    const ssize_t n = ::read(readFd, data.data() + total,
                                             size_t(qMin<qint64>(needed - total, 1 << 20)));
                    if (n <= 0) {
                        break;
                    }
                    total += n;
                }
                if (total == needed) {
                    QImage::Format imageFormat = QImage::Format_ARGB32_Premultiplied;
                    switch (format) {
                    case int(QImage::Format_RGB32): imageFormat = QImage::Format_RGB32; break;
                    case int(QImage::Format_ARGB32): imageFormat = QImage::Format_ARGB32; break;
                    case int(QImage::Format_ARGB32_Premultiplied): imageFormat = QImage::Format_ARGB32_Premultiplied; break;
                    case int(QImage::Format_RGB888): imageFormat = QImage::Format_RGB888; break;
                    case int(QImage::Format_RGBA8888): imageFormat = QImage::Format_RGBA8888; break;
                    case int(QImage::Format_RGBA8888_Premultiplied): imageFormat = QImage::Format_RGBA8888_Premultiplied; break;
                    default: break;
                    }
                    const QImage image(reinterpret_cast<const uchar *>(data.constData()),
                                       width, height, stride, imageFormat);
                    if (!image.isNull()) {
                        const QImage thumbnail = image.scaled(
                            QSize(320, 220), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                        if (!thumbnail.isNull() && thumbnail.save(outputPath, "PNG")) {
                            savedPath = outputPath;
                        }
                    }
                }
            }
        }
        ::close(readFd);
        callback(savedPath);
    });
}

void AppModel::activateWindow(const QString &windowId)
{
    if (windowId.isEmpty()) {
        return;
    }
    runKdotool(
        {QStringLiteral("windowstate"), QStringLiteral("--remove"),
         QStringLiteral("minimized"), windowId,
         QStringLiteral("windowraise"), windowId,
         QStringLiteral("windowactivate"), windowId},
        [](bool, const QString &) {});
}

void AppModel::toggleApp(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    const App &app = m_apps.at(row);
    if (app.launching) {
        return;
    }

    if (!app.running) {
        launchAppNow(desktopId);
        return;
    }

    // Toggle the first matching window between minimized and visible.
    tryToggleMinimizeExistingWindow(desktopId);
}

void AppModel::closeApp(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }

    if (tryCloseAllWindows(desktopId)) {
        return;
    }
    quitApp(desktopId);
}

void AppModel::launchNewWindow(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    const App &app = m_apps.at(row);
    if (app.launching) {
        return;
    }

    const QString actionExec = app.desktop.newWindowExec();
    if (actionExec.isEmpty()) {
        launchCommand(desktopId, app.desktop.command());
        return;
    }

    DesktopFile actionDesktop = app.desktop;
    actionDesktop.exec = actionExec;
    launchCommand(desktopId, actionDesktop.command());
}

void AppModel::quitApp(const QString &desktopId)
{
    const int row = indexOfId(desktopId);
    if (row < 0) {
        return;
    }
    const App &app = m_apps[row];

    QSet<qint64> pids;
    const auto processes = scanProcesses();
    for (const QString &token : app.tokens) {
        const auto it = processes.constFind(token);
        if (it != processes.constEnd()) {
            for (qint64 pid : it.value()) {
                pids.insert(pid);
            }
        }
    }
    const qint64 launchedPid = m_launchPids.value(desktopId, 0);
    if (launchedPid > 1) {
        pids.insert(launchedPid);
    }

    const qint64 self = QCoreApplication::applicationPid();
    for (qint64 pid : std::as_const(pids)) {
        if (pid > 1 && pid != self) {
            ::kill(static_cast<pid_t>(pid), SIGTERM);
        }
    }
    scheduleRefresh(500);
}

QString AppModel::nameAt(int row) const
{
    if (row < 0 || row >= m_apps.size()) {
        return {};
    }
    return m_apps.at(row).desktop.name;
}

QString AppModel::iconAt(int row) const
{
    if (row < 0 || row >= m_apps.size()) {
        return QStringLiteral("application-x-executable");
    }
    return iconFor(m_apps.at(row).desktop);
}

QString AppModel::desktopIdAt(int row) const
{
    if (row < 0 || row >= m_apps.size()) {
        return {};
    }
    return m_apps.at(row).desktop.id;
}

bool AppModel::isRunningAt(int row) const
{
    return row >= 0 && row < m_apps.size() && m_apps.at(row).running;
}

bool AppModel::isLaunchingAt(int row) const
{
    return row >= 0 && row < m_apps.size() && m_apps.at(row).launching;
}

void AppModel::setLaunching(App &app, int row, bool launching)
{
    if (app.launching == launching) {
        return;
    }
    app.launching = launching;
    Q_EMIT dataChanged(index(row), index(row), {LaunchingRole});
    updateAnyLaunching();
}

void AppModel::updateAnyLaunching()
{
    bool any = false;
    for (const App &app : std::as_const(m_apps)) {
        if (app.launching) {
            any = true;
            break;
        }
    }
    if (any != m_anyLaunching) {
        m_anyLaunching = any;
        Q_EMIT anyLaunchingChanged();
    }
}

void AppModel::scheduleRefresh(int delayMs)
{
    QTimer::singleShot(delayMs, this, &AppModel::refreshProcesses);
}

void AppModel::refreshProcesses()
{
    const auto processes = scanProcesses();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    for (int row = 0; row < m_apps.size(); ++row) {
        App &app = m_apps[row];

        bool running = false;
        for (const QString &token : std::as_const(app.tokens)) {
            if (processes.contains(token)) {
                running = true;
                break;
            }
        }

        const qint64 launchPid = m_launchPids.value(app.desktop.id, 0);
        const bool launchPidAlive = launchPid > 0 && pidAlive(launchPid);
        if (launchPidAlive) {
            running = true;
        }

        bool launching = app.launching;
        if (launching) {
            const qint64 age = now - app.launchStartedMs;
            if (running && age > 700) {
                launching = false;
            } else if (!launchPidAlive && age > 12000) {
                launching = false;
            } else if (!launchPidAlive && !running && age > 6000) {
                launching = false;
            }
        }

        if (!running && !launching) {
            m_launchPids.remove(app.desktop.id);
        }

        const bool wasRunning = app.running;
        const bool wasLaunching = app.launching;
        if (running != wasRunning || launching != wasLaunching) {
            app.running = running;
            app.launching = launching;
            QVector<int> roles;
            if (running != wasRunning) {
                roles.append(RunningRole);
            }
            if (launching != wasLaunching) {
                roles.append(LaunchingRole);
            }
            Q_EMIT dataChanged(index(row), index(row), roles);
        }

        if (!app.pinned) {
            if (app.running || app.launching) {
                app.missingRefreshCount = 0;
            } else {
                ++app.missingRefreshCount;
            }
        }
    }

    // Remove transient apps after they have been gone for two polls.
    bool removed = false;
    for (int row = m_apps.size() - 1; row >= 0; --row) {
        const App &app = m_apps.at(row);
        if (!app.pinned && !app.running && !app.launching && app.missingRefreshCount >= 2) {
            beginRemoveRows(QModelIndex(), row, row);
            m_launchPids.remove(app.desktop.id);
            m_apps.removeAt(row);
            endRemoveRows();
            removed = true;
        }
    }
    if (removed) {
        Q_EMIT countChanged();
    }

    refreshTransientApps(processes);
    updateAnyLaunching();
}

void AppModel::refreshTransientApps(const QHash<QString, QList<qint64>> &processes)
{
    QSet<QString> claimed;
    for (const App &app : std::as_const(m_apps)) {
        claimed.unite(app.tokens);
    }

    const QString ownDesktopFile = QCoreApplication::applicationName() + QStringLiteral(".desktop");

    QVector<DesktopFile> additions;
    for (const DesktopFile &df : m_allApps->entries()) {
        if (df.terminal || df.id == ownDesktopFile || m_config->hiddenApps().contains(df.id)) {
            continue;
        }
        if (indexOfId(df.id) >= 0) {
            continue;
        }

        const auto tokensIt = m_allTokens.constFind(df.id);
        if (tokensIt == m_allTokens.constEnd() || tokensIt.value().isEmpty()) {
            continue;
        }

        bool overlaps = false;
        for (const QString &token : tokensIt.value()) {
            if (claimed.contains(token)) {
                overlaps = true;
                break;
            }
        }
        if (overlaps) {
            continue;
        }

        bool running = false;
        for (const QString &token : tokensIt.value()) {
            if (processes.contains(token)) {
                running = true;
                break;
            }
        }
        if (!running) {
            continue;
        }

        additions.append(df);
        claimed.unite(tokensIt.value());
    }

    if (additions.isEmpty()) {
        return;
    }

    const int first = m_apps.size();
    beginInsertRows(QModelIndex(), first, first + additions.size() - 1);
    for (const DesktopFile &df : std::as_const(additions)) {
        App app;
        app.desktop = df;
        app.tokens = m_allTokens.value(df.id);
        app.pinned = false;
        app.running = true;
        m_apps.append(app);
    }
    endInsertRows();
    Q_EMIT countChanged();
}

QHash<QString, QList<qint64>> AppModel::scanProcesses() const
{
    QHash<QString, QList<qint64>> result;
    const QStringList entries = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    const qint64 self = QCoreApplication::applicationPid();

    for (const QString &entry : entries) {
        bool ok = false;
        const qint64 pid = entry.toLongLong(&ok);
        if (!ok || pid == self) {
            continue;
        }

        QFile cmdline(QStringLiteral("/proc/") + entry + QStringLiteral("/cmdline"));
        if (!cmdline.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QByteArray data = cmdline.read(8192);
        if (data.isEmpty()) {
            continue;
        }

        const QString fullCmdline = QString::fromUtf8(data).toLower();
        if (fullCmdline.contains(QLatin1String("--service"))
            || fullCmdline.contains(QLatin1String(" service run"))
            || fullCmdline.contains(QLatin1String("--daemon"))
            || fullCmdline.contains(QLatin1String("--tray"))
            || fullCmdline.contains(QLatin1String("--gapplication-service"))
            || fullCmdline.contains(QLatin1String("--background"))
            || fullCmdline.contains(QLatin1String("--headless"))
            || fullCmdline.contains(QLatin1String("--no-window"))) {
            continue;
        }

        QSet<QString> tokens;
        const QList<QByteArray> parts = data.split('\0');
        for (const QByteArray &part : parts) {
            if (part.isEmpty()) {
                continue;
            }
            considerProcessArgument(tokens, QString::fromUtf8(part));
        }

        const QString exe = QFile::symLinkTarget(QStringLiteral("/proc/") + entry + QStringLiteral("/exe"));
        if (!exe.isEmpty()) {
            addProcessToken(tokens, QFileInfo(exe).fileName());
        }

        for (const QString &token : std::as_const(tokens)) {
            QList<qint64> &pids = result[token];
            if (!pids.contains(pid)) {
                pids.append(pid);
            }
        }
    }

    return result;
}

bool AppModel::pidAlive(qint64 pid)
{
    return pid > 0 && QFileInfo::exists(QStringLiteral("/proc/") + QString::number(pid));
}
