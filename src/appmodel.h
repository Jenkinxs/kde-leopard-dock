#pragma once

#include <QAbstractListModel>
#include <functional>
#include <QHash>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include "desktopfile.h"

class AppModel;
class DockConfig;

/**
 * Flat list of every installed application, used by the "Add Application" picker.
 */
class AllAppsModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        IconRole,
        DesktopIdRole,
    };

    explicit AllAppsModel(QObject *parent = nullptr);

    void setEntries(const QVector<DesktopFile> &entries);
    const QVector<DesktopFile> &entries() const { return m_entries; }
    const DesktopFile *findById(const QString &desktopId) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<DesktopFile> m_entries;
};

/**
 * Filters AllAppsModel by a search query and removes apps already pinned to the dock.
 */
class AllAppsFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)

public:
    AllAppsFilterModel(AllAppsModel *source, AppModel *appModel, QObject *parent = nullptr);

    QString query() const { return m_query; }
    void setQuery(const QString &query);

    void refresh() { invalidateFilter(); }

Q_SIGNALS:
    void queryChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    AppModel *m_appModel;
    QString m_query;
};

/**
 * The apps pinned to the dock, plus their running/launching state.
 */
class AppModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool anyLaunching READ anyLaunching NOTIFY anyLaunchingChanged)
    Q_PROPERTY(QStringList hiddenApps READ hiddenApps NOTIFY hiddenAppsChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        IconRole,
        DesktopIdRole,
        RunningRole,
        LaunchingRole,
        PinnedRole,
    };

    explicit AppModel(DockConfig *config, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_apps.size(); }
    bool anyLaunching() const { return m_anyLaunching; }

    AllAppsModel *allApps() const { return m_allApps; }
    AllAppsFilterModel *allAppsFilter() const { return m_filter; }

    Q_INVOKABLE void launchApp(const QString &desktopId);
    Q_INVOKABLE void toggleApp(const QString &desktopId);
    Q_INVOKABLE void requestWindows(const QString &desktopId, bool forcePreviews = false);
    Q_INVOKABLE void activateWindow(const QString &windowId);
    Q_INVOKABLE void closeApp(const QString &desktopId);
    Q_INVOKABLE void launchNewWindow(const QString &desktopId);
    Q_INVOKABLE void quitApp(const QString &desktopId);
    Q_INVOKABLE void removeApp(const QString &desktopId);
    Q_INVOKABLE void addApp(const QString &desktopId);
    Q_INVOKABLE void resetDefaults();
    Q_INVOKABLE bool isPinned(const QString &desktopId) const;
    Q_INVOKABLE bool isPinnedAt(int row) const;
    Q_INVOKABLE void hideApp(const QString &desktopId);
    Q_INVOKABLE void unhideApp(const QString &desktopId);
    Q_INVOKABLE bool isHidden(const QString &desktopId) const;
    Q_INVOKABLE QString appNameForId(const QString &desktopId) const;
    Q_INVOKABLE bool hasCustomIcon(const QString &desktopId) const;
    Q_INVOKABLE void setCustomIcon(const QString &desktopId, const QUrl &iconUrl);
    Q_INVOKABLE void resetCustomIcon(const QString &desktopId);

    QStringList hiddenApps() const;

    Q_INVOKABLE QString nameAt(int row) const;
    Q_INVOKABLE QString iconAt(int row) const;
    Q_INVOKABLE QString desktopIdAt(int row) const;
    Q_INVOKABLE bool isRunningAt(int row) const;
    Q_INVOKABLE bool isLaunchingAt(int row) const;

Q_SIGNALS:
    void countChanged();
    void anyLaunchingChanged();
    void pinnedChanged();
    void hiddenAppsChanged();
    void windowsReady(const QString &desktopId, const QVariantList &windows);

private Q_SLOTS:
    void refreshProcesses();

private:
    struct App {
        DesktopFile desktop;
        QSet<QString> tokens;
        bool pinned = false;
        bool running = false;
        bool launching = false;
        int missingRefreshCount = 0;
        qint64 launchPid = 0;
        qint64 launchStartedMs = 0;
    };

    void loadDock();
    QString iconFor(const DesktopFile &desktop) const;
    QStringList defaultIds() const;
    QString activationPattern(const DesktopFile &desktop) const;
    bool tryActivateExistingWindow(const QString &desktopId);
    bool tryToggleMinimizeExistingWindow(const QString &desktopId);
    bool tryCloseAllWindows(const QString &desktopId);
    bool runKdotool(const QStringList &arguments,
                    const std::function<void(bool, const QString &)> &callback);
    void captureWindowThumbnail(const QString &windowId, const QString &outputPath,
                                const std::function<void(const QString &)> &callback);
    void launchAppNow(const QString &desktopId);
    void launchCommand(const QString &desktopId, const DesktopFile::Command &command);
    QStringList currentIds() const;
    int indexOfId(const QString &desktopId) const;
    void persist();
    void setLaunching(App &app, int row, bool launching);
    void updateAnyLaunching();
    void scheduleRefresh(int delayMs);
    void refreshTransientApps(const QHash<QString, QList<qint64>> &processes);
    QHash<QString, QList<qint64>> scanProcesses() const;
    static bool pidAlive(qint64 pid);

    DockConfig *m_config;
    QVector<App> m_apps;
    AllAppsModel *m_allApps;
    AllAppsFilterModel *m_filter;
    QHash<QString, QSet<QString>> m_allTokens;
    QTimer m_processTimer;
    QHash<QString, qint64> m_launchPids;
    bool m_anyLaunching = false;
    std::unique_ptr<QTemporaryDir> m_windowThumbDir;
    int m_windowRequestGeneration = 0;
};
