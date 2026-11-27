#pragma once

#include <QObject>
#include <QPointer>
#include <QSize>
#include <QTimer>

class QQuickWindow;
class QPropertyAnimation;
class QProcess;
class QScreen;

namespace LayerShellQt {
class Window;
}

class DockController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal demoPointerX READ demoPointerX CONSTANT)
    Q_PROPERTY(bool demoMenu READ demoMenu CONSTANT)
    Q_PROPERTY(bool suppressHover READ suppressHover CONSTANT)
    Q_PROPERTY(bool demoPicker READ demoPicker CONSTANT)
    Q_PROPERTY(bool demoSettings READ demoSettings CONSTANT)
    Q_PROPERTY(int hiddenOffset READ hiddenOffset WRITE setHiddenOffset NOTIFY hiddenOffsetChanged)
    Q_PROPERTY(bool smartHideActive READ smartHideActive NOTIFY smartHideActiveChanged)

public:
    explicit DockController(QObject *parent = nullptr);

    void attachWindow(QQuickWindow *window);
    void showWindow();
    void setDemoOptions(qreal pointerX, bool demoMenu, bool suppressHover, bool demoPicker, bool demoSettings);

    qreal demoPointerX() const { return m_demoPointerX; }
    bool demoMenu() const { return m_demoMenu; }
    bool suppressHover() const { return m_suppressHover; }
    bool demoPicker() const { return m_demoPicker; }
    bool demoSettings() const { return m_demoSettings; }

    int hiddenOffset() const { return m_hiddenOffset; }
    void setHiddenOffset(int offset);

    bool smartHideActive() const { return m_smartHideActive; }

    Q_INVOKABLE void setMenuKeyboardActive(bool active);
    Q_INVOKABLE void setDesiredSurfaceSize(int width, int height);
    Q_INVOKABLE void setDockHidden(bool hidden, int surfaceHeight = -1);
    Q_INVOKABLE void setSmartHideMonitoring(bool enabled);
    Q_INVOKABLE void setGenieAnimation(bool enabled);
    Q_INVOKABLE void setMinimizeEffect(int effect);
    Q_INVOKABLE void setDockBottomMargin(int margin);
    Q_INVOKABLE void openTrash();
    Q_INVOKABLE void quitDock();

Q_SIGNALS:
    void hiddenOffsetChanged();
    void smartHideActiveChanged();

private:
    void setupLayerShell();
    void positionWindowX11();
    void querySmartHideState();
    void setSmartHideActive(bool active);
    void applyMinimizeEffect();
    void callEffectMethod(const QString &method, const QString &effect);
    static bool isWayland();

    QPointer<QQuickWindow> m_window;
    LayerShellQt::Window *m_layerShell = nullptr;
    QPropertyAnimation *m_hideAnimation = nullptr;
    qreal m_demoPointerX = -1;
    bool m_demoMenu = false;
    bool m_suppressHover = false;
    bool m_demoPicker = false;
    bool m_demoSettings = false;
    bool m_dockHidden = false;
    QSize m_desiredSize;
    QTimer m_smartHideTimer;
    bool m_smartHideMonitoring = false;
    bool m_smartHideActive = false;
    bool m_smartHideQueryRunning = false;
    bool m_genieEnabled = true;
    int m_minimizeEffect = 1;
    int m_bottomMargin = 0;
    int m_hiddenOffset = 0;
};
