#include "appmodel.h"
#include "dockconfig.h"
#include "dockcontroller.h"
#include "themeiconprovider.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QStandardPaths>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include <utility>

#include <LayerShellQt/Shell>

int main(int argc, char *argv[])
{
    // The QML is embedded in the executable under a stable qrc: URL. Qt's disk
    // cache can otherwise keep serving compiled QML from an older package even
    // after an upgrade. Always compile the embedded QML from this build.
    qputenv("QML_DISABLE_DISK_CACHE", "1");

    // Must happen before QGuiApplication: selects the layer-shell platform shell.
    LayerShellQt::Shell::useLayerShell();
    QQuickWindow::setDefaultAlphaBuffer(true);

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("leopard-dock"));
    app.setApplicationDisplayName(QStringLiteral("Leopard Dock"));
    app.setOrganizationName(QStringLiteral("leopard-dock"));
    app.setDesktopFileName(QStringLiteral("leopard-dock"));
    app.setApplicationVersion(QStringLiteral("1.10.4"));

    // Headless/offscreen sessions have no platform theme, and some minimal
    // sessions do not provide an icon theme either. Build the icon search
    // path explicitly from the XDG data dirs, with the standard defaults.
    QStringList iconSearchPaths;
    const QByteArray xdgDataHome = qgetenv("XDG_DATA_HOME");
    const QString dataHome = xdgDataHome.isEmpty()
        ? QDir::homePath() + QStringLiteral("/.local/share")
        : QString::fromLocal8Bit(xdgDataHome);
    iconSearchPaths.append(dataHome + QStringLiteral("/icons"));

    QStringList dataDirs;
    const QByteArray xdgDataDirs = qgetenv("XDG_DATA_DIRS");
    if (!xdgDataDirs.isEmpty()) {
        for (const QByteArray &dir : xdgDataDirs.split(':')) {
            if (!dir.isEmpty()) {
                dataDirs.append(QString::fromLocal8Bit(dir));
            }
        }
    } else {
        dataDirs = {QStringLiteral("/usr/local/share"), QStringLiteral("/usr/share")};
    }
    for (const QString &dir : std::as_const(dataDirs)) {
        iconSearchPaths.append(dir + QStringLiteral("/icons"));
    }
    QIcon::setThemeSearchPaths(iconSearchPaths);

    if (QIcon::themeName().isEmpty()) {
        QIcon::setThemeName(QStringLiteral("breeze"));
    }
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("A Mac OS X Leopard-style dock for KDE Plasma"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption screenshotOption(
        QStringList{QStringLiteral("screenshot")},
        QStringLiteral("Render the dock, save a PNG and quit."),
        QStringLiteral("file"));
    QCommandLineOption screenshotDelayOption(
        QStringList{QStringLiteral("screenshot-delay")},
        QStringLiteral("Delay in milliseconds before taking the screenshot."),
        QStringLiteral("ms"),
        QStringLiteral("900"));
    QCommandLineOption demoHoverOption(
        QStringList{QStringLiteral("demo-hover")},
        QStringLiteral("Pretend the pointer is at this window X coordinate (debug)."),
        QStringLiteral("x"));
    QCommandLineOption demoMenuOption(
        QStringList{QStringLiteral("demo-menu")},
        QStringLiteral("Open the dock context menu on startup (debug)."));
    QCommandLineOption demoRestOption(
        QStringList{QStringLiteral("demo-rest")},
        QStringLiteral("Pretend the pointer is away from the dock (debug)."));
    QCommandLineOption demoPickerOption(
        QStringList{QStringLiteral("demo-picker")},
        QStringLiteral("Open the application picker on startup (debug)."));
    QCommandLineOption demoLaunchOption(
        QStringList{QStringLiteral("demo-launch")},
        QStringLiteral("Launch this desktop ID after startup (debug)."),
        QStringLiteral("desktop-id"));
    QCommandLineOption demoToggleOption(
        QStringList{QStringLiteral("demo-toggle")},
        QStringLiteral("Toggle this desktop ID after startup (debug)."),
        QStringLiteral("desktop-id"));
    QCommandLineOption demoCloseOption(
        QStringList{QStringLiteral("demo-close")},
        QStringLiteral("Close this desktop ID after startup (debug)."),
        QStringLiteral("desktop-id"));
    QCommandLineOption demoNewWindowOption(
        QStringList{QStringLiteral("demo-newwindow")},
        QStringLiteral("Open another window of this desktop ID (debug)."),
        QStringLiteral("desktop-id"));
    QCommandLineOption demoAutohideOption(
        QStringList{QStringLiteral("demo-autohide")},
        QStringLiteral("Exercise the hide/show animation (debug)."));
    QCommandLineOption demoSettingsOption(
        QStringList{QStringLiteral("demo-settings")},
        QStringLiteral("Open the appearance panel on startup (debug)."));
    QCommandLineOption demoCustomIconOption(
        QStringList{QStringLiteral("demo-custom-icon")},
        QStringLiteral("Assign a custom icon: desktop-id=/path/to/icon.png (debug)."),
        QStringLiteral("assignment"));
    parser.addOption(screenshotOption);
    parser.addOption(screenshotDelayOption);
    parser.addOption(demoHoverOption);
    parser.addOption(demoMenuOption);
    parser.addOption(demoRestOption);
    parser.addOption(demoPickerOption);
    parser.addOption(demoLaunchOption);
    parser.addOption(demoToggleOption);
    parser.addOption(demoCloseOption);
    parser.addOption(demoNewWindowOption);
    parser.addOption(demoAutohideOption);
    parser.addOption(demoSettingsOption);
    parser.addOption(demoCustomIconOption);
    parser.process(app);

    qreal demoPointerX = -1;
    if (parser.isSet(demoHoverOption)) {
        bool ok = false;
        const qreal value = parser.value(demoHoverOption).toDouble(&ok);
        if (ok) {
            demoPointerX = value;
        }
    }

    DockConfig config;
    AppModel appModel(&config);
    if (parser.isSet(demoCustomIconOption)) {
        const QString assignment = parser.value(demoCustomIconOption);
        const int equals = assignment.indexOf(QLatin1Char('='));
        if (equals > 0) {
            appModel.setCustomIcon(assignment.left(equals),
                                   QUrl::fromLocalFile(assignment.mid(equals + 1)));
        }
    }
    DockController controller;
    controller.setDemoOptions(demoPointerX, parser.isSet(demoMenuOption),
                              parser.isSet(demoRestOption), parser.isSet(demoPickerOption),
                              parser.isSet(demoSettingsOption));

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("themeicon"), new ThemeIconProvider);
    engine.rootContext()->setContextProperty(QStringLiteral("dockConfig"), &config);
    engine.rootContext()->setContextProperty(QStringLiteral("appModel"), &appModel);
    engine.rootContext()->setContextProperty(QStringLiteral("allAppsProxy"), appModel.allAppsFilter());
    engine.rootContext()->setContextProperty(QStringLiteral("dockController"), &controller);

    engine.load(QUrl(QStringLiteral("qrc:/qml/Dock.qml")));
    if (engine.rootObjects().isEmpty()) {
        qCritical("leopard-dock: failed to load QML");
        return 1;
    }

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        qCritical("leopard-dock: root object is not a window");
        return 1;
    }

    controller.attachWindow(window);
    controller.showWindow();

    if (parser.isSet(demoLaunchOption)) {
        const QString desktopId = parser.value(demoLaunchOption);
        QTimer::singleShot(400, &app, [&appModel, desktopId]() {
            appModel.launchApp(desktopId);
        });
    }

    if (parser.isSet(demoToggleOption)) {
        const QString desktopId = parser.value(demoToggleOption);
        QTimer::singleShot(1000, &app, [&appModel, desktopId]() {
            appModel.toggleApp(desktopId);
        });
    }

    if (parser.isSet(demoCloseOption)) {
        const QString desktopId = parser.value(demoCloseOption);
        QTimer::singleShot(1000, &app, [&appModel, desktopId]() {
            appModel.closeApp(desktopId);
        });
    }

    if (parser.isSet(demoNewWindowOption)) {
        const QString desktopId = parser.value(demoNewWindowOption);
        QTimer::singleShot(1000, &app, [&appModel, desktopId]() {
            appModel.launchNewWindow(desktopId);
        });
    }

    if (parser.isSet(demoAutohideOption)) {
        QTimer::singleShot(1000, &app, [&controller, window]() {
            controller.setDockHidden(true, window->height());
        });
        QTimer::singleShot(2600, &app, [&controller]() {
            controller.setDockHidden(false);
        });
    }

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        const int delay = qMax(50, parser.value(screenshotDelayOption).toInt());
        QTimer::singleShot(delay, &app, [window, path]() {
            const QImage image = window->grabWindow();
            if (image.isNull() || !image.save(path)) {
                qWarning("leopard-dock: could not write screenshot to %s", qPrintable(path));
            } else {
                qInfo("leopard-dock: screenshot written to %s", qPrintable(path));
            }
            QCoreApplication::exit(0);
        });
    }

    return app.exec();
}
