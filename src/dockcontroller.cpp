#include "dockcontroller.h"

#include "processlauncher.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QEasingCurve>
#include <QGuiApplication>
#include <QProcess>
#include <QPropertyAnimation>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <memory>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>

#include <LayerShellQt/Window>

DockController::DockController(QObject *parent)
    : QObject(parent)
{
    m_hideAnimation = new QPropertyAnimation(this, "hiddenOffset", this);
    m_hideAnimation->setDuration(220);
    m_hideAnimation->setEasingCurve(QEasingCurve::OutCubic);

    m_smartHideTimer.setInterval(800);
    connect(&m_smartHideTimer, &QTimer::timeout, this, &DockController::querySmartHideState);
}

bool DockController::isWayland()
{
    return QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
}

void DockController::attachWindow(QQuickWindow *window)
{
    m_window = window;

    if (isWayland()) {
        if (QScreen *screen = QGuiApplication::primaryScreen()) {
            window->setScreen(screen);
        }
        setupLayerShell();
    } else {
        if (m_desiredSize.isValid()) {
            window->resize(m_desiredSize);
        }
        connect(window, &QWindow::heightChanged, this, &DockController::positionWindowX11);
        connect(window, &QWindow::widthChanged, this, &DockController::positionWindowX11);
        if (QScreen *screen = QGuiApplication::primaryScreen()) {
            connect(screen, &QScreen::geometryChanged, this, &DockController::positionWindowX11);
        }
        QTimer::singleShot(0, this, &DockController::positionWindowX11);
    }
}

void DockController::setupLayerShell()
{
    m_layerShell = LayerShellQt::Window::get(m_window);
    if (!m_layerShell) {
        return;
    }

    m_layerShell->setScope(QStringLiteral("leopard-dock"));
    m_layerShell->setLayer(LayerShellQt::Window::LayerTop);
    m_layerShell->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorBottom));
    m_layerShell->setExclusiveZone(-1);
    m_layerShell->setMargins(QMargins(0, 0, 0, m_bottomMargin - m_hiddenOffset));
    m_layerShell->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);

    // Layer-shell surfaces are sized by the compositor. The QML side computes
    // the size it needs (including hover magnification, menus and panels) and
    // calls setDesiredSurfaceSize(), which forwards the request here.
    if (m_desiredSize.isValid()) {
        m_layerShell->setDesiredSize(m_desiredSize);
    }
}

void DockController::showWindow()
{
    if (!m_window) {
        return;
    }
    m_window->show();
    if (!isWayland()) {
        positionWindowX11();
    }
}

void DockController::positionWindowX11()
{
    if (!m_window || isWayland()) {
        return;
    }
    QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) {
        return;
    }
    const QRect geo = screen->geometry();
    const int x = geo.x() + (geo.width() - m_window->width()) / 2;
    const int y = geo.y() + geo.height() - m_window->height() - m_bottomMargin + m_hiddenOffset;
    m_window->setPosition(x, y);
}

void DockController::setHiddenOffset(int offset)
{
    if (offset == m_hiddenOffset) {
        return;
    }
    m_hiddenOffset = offset;
    if (m_layerShell) {
        m_layerShell->setMargins(QMargins(0, 0, 0, m_bottomMargin - m_hiddenOffset));
    } else {
        positionWindowX11();
    }
    Q_EMIT hiddenOffsetChanged();
}

void DockController::setSmartHideMonitoring(bool enabled)
{
    if (enabled == m_smartHideMonitoring) {
        return;
    }
    m_smartHideMonitoring = enabled;
    if (enabled) {
        m_smartHideTimer.start();
        querySmartHideState();
    } else {
        m_smartHideTimer.stop();
        m_smartHideQueryRunning = false;
        setSmartHideActive(false);
    }
}

void DockController::setSmartHideActive(bool active)
{
    if (active == m_smartHideActive) {
        return;
    }
    m_smartHideActive = active;
    Q_EMIT smartHideActiveChanged();
}

void DockController::querySmartHideState()
{
    if (!m_smartHideMonitoring || m_smartHideQueryRunning) {
        return;
    }
    const QString kdotool = QStandardPaths::findExecutable(QStringLiteral("kdotool"));
    if (kdotool.isEmpty()) {
        setSmartHideActive(false);
        return;
    }

    m_smartHideQueryRunning = true;
    auto *process = new QProcess(this);
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int, QProcess::ExitStatus status) {
        const QString output = QString::fromUtf8(process->readAllStandardOutput());
        process->deleteLater();
        if (!m_smartHideMonitoring) {
            m_smartHideQueryRunning = false;
            return;
        }
        if (status != QProcess::NormalExit) {
            m_smartHideQueryRunning = false;
            setSmartHideActive(false);
            return;
        }

        static const QRegularExpression uuidPattern(QStringLiteral("\\{[0-9a-fA-F-]{36}\\}"));
        QSet<QString> ids;
        QRegularExpressionMatchIterator matches = uuidPattern.globalMatch(output);
        while (matches.hasNext()) {
            ids.insert(matches.next().captured(0));
        }
        if (ids.isEmpty()) {
            m_smartHideQueryRunning = false;
            setSmartHideActive(false);
            return;
        }

        auto state = std::make_shared<QPair<int, bool>>(ids.size(), false);
        for (const QString &uuid : std::as_const(ids)) {
            QDBusMessage message = QDBusMessage::createMethodCall(
                QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
                QStringLiteral("org.kde.KWin"), QStringLiteral("getWindowInfo"));
            message << uuid;
            auto *watcher = new QDBusPendingCallWatcher(
                QDBusConnection::sessionBus().asyncCall(message, 700), this);
            connect(watcher, &QDBusPendingCallWatcher::finished, this,
                    [this, state](QDBusPendingCallWatcher *call) {
                call->deleteLater();
                if (!call->isError() && call->reply().type() == QDBusMessage::ReplyMessage
                    && !call->reply().arguments().isEmpty()) {
                    const QVariant argument = call->reply().arguments().constFirst();
                    QVariantMap info;
                    if (argument.canConvert<QDBusArgument>()) {
                        QDBusArgument dbusArgument = argument.value<QDBusArgument>();
                        dbusArgument >> info;
                    } else {
                        info = argument.toMap();
                    }

                    auto inner = [](const QVariant &value) {
                        if (value.userType() == qMetaTypeId<QDBusVariant>()) {
                            return value.value<QDBusVariant>().variant();
                        }
                        return value;
                    };
                    const bool minimized = inner(info.value(QStringLiteral("minimized"))).toBool();
                    const bool fullscreen = inner(info.value(QStringLiteral("fullscreen"))).toBool();
                    const bool skipTaskbar = inner(info.value(QStringLiteral("skipTaskbar"))).toBool();
                    const int type = inner(info.value(QStringLiteral("type"))).toInt();
                    const int maximizeH = inner(info.value(QStringLiteral("maximizeHorizontal"))).toInt();
                    const int maximizeV = inner(info.value(QStringLiteral("maximizeVertical"))).toInt();
                    const QString resourceClass = inner(info.value(QStringLiteral("resourceClass"))).toString();
                    const qint64 pid = inner(info.value(QStringLiteral("pid"))).toLongLong();

                    const bool isOurDock = pid == QCoreApplication::applicationPid()
                        || resourceClass.contains(QLatin1String("leopard-dock"), Qt::CaseInsensitive);
                    if (!isOurDock && !minimized && !skipTaskbar && type == 0
                        && (fullscreen || (maximizeH != 0 && maximizeV != 0))) {
                        state->second = true;
                    }
                }

                if (--state->first == 0) {
                    m_smartHideQueryRunning = false;
                    if (m_smartHideMonitoring) {
                        setSmartHideActive(state->second);
                    }
                }
            });
        }
    });
    connect(process, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_smartHideQueryRunning = false;
            setSmartHideActive(false);
        }
    });

    auto *timeout = new QTimer(process);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, this, [process]() {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
        }
    });
    timeout->start(1200);

    process->setProgram(kdotool);
    process->setArguments({QStringLiteral("search"), QStringLiteral("--class"),
                           QStringLiteral(".*"), QStringLiteral("getwindowid"),
                           QStringLiteral("%@")});
    process->start();
}

void DockController::callEffectMethod(const QString &method, const QString &effect)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"), method);
    message << effect;
    QDBusConnection::sessionBus().asyncCall(message, 1000);
}

void DockController::applyMinimizeEffect()
{
    if (!m_genieEnabled) {
        callEffectMethod(QStringLiteral("unloadEffect"), QStringLiteral("magiclamp"));
        callEffectMethod(QStringLiteral("unloadEffect"), QStringLiteral("squash"));
        return;
    }
    if (m_minimizeEffect == 1) {
        callEffectMethod(QStringLiteral("unloadEffect"), QStringLiteral("magiclamp"));
        callEffectMethod(QStringLiteral("loadEffect"), QStringLiteral("squash"));
    } else {
        callEffectMethod(QStringLiteral("unloadEffect"), QStringLiteral("squash"));
        callEffectMethod(QStringLiteral("loadEffect"), QStringLiteral("magiclamp"));
    }
}

void DockController::setGenieAnimation(bool enabled)
{
    m_genieEnabled = enabled;
    applyMinimizeEffect();
}

void DockController::setMinimizeEffect(int effect)
{
    effect = qBound(0, effect, 1);
    if (effect == m_minimizeEffect) {
        return;
    }
    m_minimizeEffect = effect;
    applyMinimizeEffect();
}

void DockController::setDockBottomMargin(int margin)
{
    margin = qBound(-200, margin, 400);
    if (margin == m_bottomMargin) {
        return;
    }
    m_bottomMargin = margin;
    if (m_layerShell) {
        m_layerShell->setMargins(QMargins(0, 0, 0, m_bottomMargin - m_hiddenOffset));
    } else {
        positionWindowX11();
    }
}

void DockController::setDockHidden(bool hidden, int surfaceHeight)
{
    if (hidden == m_dockHidden) {
        return;
    }
    m_dockHidden = hidden;
    if (!m_window) {
        return;
    }

    // Leave a thin strip of the surface at the screen edge so that the dock
    // can be revealed again with the pointer, and so negative layer-shell
    // margins never push the whole surface out of reach.
    const int baseHeight = surfaceHeight > 0 ? surfaceHeight : m_window->height();
    const int target = hidden ? qMax(0, baseHeight + m_bottomMargin - 4) : 0;

    m_hideAnimation->stop();
    m_hideAnimation->setStartValue(m_hiddenOffset);
    m_hideAnimation->setEndValue(target);
    m_hideAnimation->start();
}

void DockController::setDesiredSurfaceSize(int width, int height)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    m_desiredSize = QSize(width, height);
    if (m_layerShell) {
        m_layerShell->setDesiredSize(m_desiredSize);
    } else if (m_window) {
        m_window->resize(m_desiredSize);
    }
}

void DockController::setMenuKeyboardActive(bool active)
{
    if (m_layerShell) {
        m_layerShell->setKeyboardInteractivity(active
                ? LayerShellQt::Window::KeyboardInteractivityOnDemand
                : LayerShellQt::Window::KeyboardInteractivityNone);
    }
    if (active && m_window) {
        m_window->requestActivate();
    }
}

void DockController::openTrash()
{
    const QString dolphin = QStandardPaths::findExecutable(QStringLiteral("dolphin"));
    if (!dolphin.isEmpty()) {
        ProcessLauncher::startDetached(dolphin, {QStringLiteral("trash:/")});
        return;
    }
    ProcessLauncher::startDetached(QStringLiteral("xdg-open"), {QStringLiteral("trash:/")});
}

void DockController::quitDock()
{
    QCoreApplication::quit();
}

void DockController::setDemoOptions(qreal pointerX, bool demoMenu, bool suppressHover, bool demoPicker, bool demoSettings)
{
    m_demoPointerX = pointerX;
    m_demoMenu = demoMenu;
    m_suppressHover = suppressHover;
    m_demoPicker = demoPicker;
    m_demoSettings = demoSettings;
}
