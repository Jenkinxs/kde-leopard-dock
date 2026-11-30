#pragma once

#include <QObject>
#include <QSettings>
#include <QStringList>

class DockConfig : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int iconSize READ iconSize WRITE setIconSize NOTIFY iconSizeChanged)
    Q_PROPERTY(bool magnificationEnabled READ magnificationEnabled WRITE setMagnificationEnabled NOTIFY magnificationEnabledChanged)
    Q_PROPERTY(bool labelsEnabled READ labelsEnabled WRITE setLabelsEnabled NOTIFY labelsEnabledChanged)
    Q_PROPERTY(int autoHideMode READ autoHideMode WRITE setAutoHideMode NOTIFY autoHideModeChanged)
    Q_PROPERTY(bool genieAnimation READ genieAnimation WRITE setGenieAnimation NOTIFY genieAnimationChanged)
    Q_PROPERTY(qreal shelfThickness READ shelfThickness WRITE setShelfThickness NOTIFY shelfThicknessChanged)
    Q_PROPERTY(qreal shelfTaper READ shelfTaper WRITE setShelfTaper NOTIFY shelfTaperChanged)
    Q_PROPERTY(int dockBottomMargin READ dockBottomMargin WRITE setDockBottomMargin NOTIFY dockBottomMarginChanged)
    Q_PROPERTY(int minimizeEffect READ minimizeEffect WRITE setMinimizeEffect NOTIFY minimizeEffectChanged)
    Q_PROPERTY(qreal maxScale READ maxScale WRITE setMaxScale NOTIFY maxScaleChanged)

public:
    explicit DockConfig(QObject *parent = nullptr);

    int iconSize() const;
    void setIconSize(int size);

    bool magnificationEnabled() const;
    void setMagnificationEnabled(bool enabled);

    bool labelsEnabled() const;
    void setLabelsEnabled(bool enabled);

    int autoHideMode() const;
    void setAutoHideMode(int mode);

    bool genieAnimation() const;
    void setGenieAnimation(bool enabled);

    qreal shelfThickness() const;
    void setShelfThickness(qreal factor);

    qreal shelfTaper() const;
    void setShelfTaper(qreal factor);

    int dockBottomMargin() const;   // pixels between dock and screen bottom
    void setDockBottomMargin(int margin);

    int minimizeEffect() const;     // 0 = Magic Lamp (genie), 1 = Squash
    void setMinimizeEffect(int effect);

    qreal maxScale() const;           // maximum magnification factor
    void setMaxScale(qreal scale);

    QStringList hiddenApps() const;
    void setHiddenApps(const QStringList &ids);

    QString customIcon(const QString &desktopId) const;
    void setCustomIcon(const QString &desktopId, const QString &path);
    void clearCustomIcon(const QString &desktopId);
    QVariantMap customIcons() const;

    QStringList pinnedApps() const;
    void setPinnedApps(const QStringList &ids);

signals:
    void iconSizeChanged();
    void magnificationEnabledChanged();
    void labelsEnabledChanged();
    void autoHideModeChanged();
    void genieAnimationChanged();
    void shelfThicknessChanged();
    void shelfTaperChanged();
    void dockBottomMarginChanged();
    void minimizeEffectChanged();
    void maxScaleChanged();

private:
    QSettings m_settings;
};
