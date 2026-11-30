#include "dockconfig.h"

#include <QDir>
#include <QStandardPaths>

DockConfig::DockConfig(QObject *parent)
    : QObject(parent)
    , m_settings(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                     + QStringLiteral("/leopard-dockrc"),
                 QSettings::IniFormat)
{
}

int DockConfig::iconSize() const
{
    return qBound(32, m_settings.value(QStringLiteral("iconSize"), 56).toInt(), 112);
}

void DockConfig::setIconSize(int size)
{
    size = qBound(32, size, 112);
    if (size == iconSize()) {
        return;
    }
    m_settings.setValue(QStringLiteral("iconSize"), size);
    Q_EMIT iconSizeChanged();
}

bool DockConfig::magnificationEnabled() const
{
    return m_settings.value(QStringLiteral("magnification"), true).toBool();
}

void DockConfig::setMagnificationEnabled(bool enabled)
{
    if (enabled == magnificationEnabled()) {
        return;
    }
    m_settings.setValue(QStringLiteral("magnification"), enabled);
    Q_EMIT magnificationEnabledChanged();
}

bool DockConfig::labelsEnabled() const
{
    return m_settings.value(QStringLiteral("labels"), true).toBool();
}

void DockConfig::setLabelsEnabled(bool enabled)
{
    if (enabled == labelsEnabled()) {
        return;
    }
    m_settings.setValue(QStringLiteral("labels"), enabled);
    Q_EMIT labelsEnabledChanged();
}

int DockConfig::autoHideMode() const
{
    // 0 = never, 1 = always, 2 = smart (hide only while a fullscreen window
    // is active).
    return qBound(0, m_settings.value(QStringLiteral("autoHideMode"), 2).toInt(), 2);
}

void DockConfig::setAutoHideMode(int mode)
{
    mode = qBound(0, mode, 2);
    if (mode == autoHideMode()) {
        return;
    }
    m_settings.setValue(QStringLiteral("autoHideMode"), mode);
    Q_EMIT autoHideModeChanged();
}

bool DockConfig::genieAnimation() const
{
    return m_settings.value(QStringLiteral("genieAnimation"), true).toBool();
}

void DockConfig::setGenieAnimation(bool enabled)
{
    if (enabled == genieAnimation()) {
        return;
    }
    m_settings.setValue(QStringLiteral("genieAnimation"), enabled);
    Q_EMIT genieAnimationChanged();
}

qreal DockConfig::shelfThickness() const
{
    return qBound(0.15, m_settings.value(QStringLiteral("shelfThickness"), 0.40).toDouble(), 1.0);
}

void DockConfig::setShelfThickness(qreal factor)
{
    factor = qBound(0.15, factor, 1.0);
    if (qFuzzyCompare(factor, shelfThickness())) {
        return;
    }
    m_settings.setValue(QStringLiteral("shelfThickness"), factor);
    Q_EMIT shelfThicknessChanged();
}

qreal DockConfig::shelfTaper() const
{
    return qBound(0.0, m_settings.value(QStringLiteral("shelfTaper"), 0.04).toDouble(), 0.12);
}

void DockConfig::setShelfTaper(qreal factor)
{
    factor = qBound(0.0, factor, 0.12);
    if (qFuzzyCompare(factor, shelfTaper())) {
        return;
    }
    m_settings.setValue(QStringLiteral("shelfTaper"), factor);
    Q_EMIT shelfTaperChanged();
}

int DockConfig::dockBottomMargin() const
{
    return qBound(-200, m_settings.value(QStringLiteral("dockBottomMargin"), 0).toInt(), 400);
}

void DockConfig::setDockBottomMargin(int margin)
{
    margin = qBound(-200, margin, 400);
    if (margin == dockBottomMargin()) {
        return;
    }
    m_settings.setValue(QStringLiteral("dockBottomMargin"), margin);
    Q_EMIT dockBottomMarginChanged();
}

qreal DockConfig::maxScale() const
{
    return qBound(1.05, m_settings.value(QStringLiteral("maxScale"), 1.30).toDouble(), 1.75);
}

void DockConfig::setMaxScale(qreal scale)
{
    scale = qBound(1.05, scale, 1.75);
    if (qFuzzyCompare(scale, maxScale())) {
        return;
    }
    m_settings.setValue(QStringLiteral("maxScale"), scale);
    Q_EMIT maxScaleChanged();
}

int DockConfig::minimizeEffect() const
{
    return qBound(0, m_settings.value(QStringLiteral("minimizeEffect"), 1).toInt(), 1);
}

void DockConfig::setMinimizeEffect(int effect)
{
    effect = qBound(0, effect, 1);
    if (effect == minimizeEffect()) {
        return;
    }
    m_settings.setValue(QStringLiteral("minimizeEffect"), effect);
    Q_EMIT minimizeEffectChanged();
}

QStringList DockConfig::hiddenApps() const
{
    return m_settings.value(QStringLiteral("hiddenApps")).toStringList();
}

void DockConfig::setHiddenApps(const QStringList &ids)
{
    m_settings.setValue(QStringLiteral("hiddenApps"), ids);
}

QString DockConfig::customIcon(const QString &desktopId) const
{
    const QVariantMap icons = customIcons();
    return icons.value(desktopId).toString();
}

void DockConfig::setCustomIcon(const QString &desktopId, const QString &path)
{
    QVariantMap icons = customIcons();
    icons.insert(desktopId, path);
    m_settings.setValue(QStringLiteral("customIcons"), icons);
}

void DockConfig::clearCustomIcon(const QString &desktopId)
{
    QVariantMap icons = customIcons();
    if (icons.remove(desktopId) > 0) {
        m_settings.setValue(QStringLiteral("customIcons"), icons);
    }
}

QVariantMap DockConfig::customIcons() const
{
    return m_settings.value(QStringLiteral("customIcons")).toMap();
}

QStringList DockConfig::pinnedApps() const
{
    return m_settings.value(QStringLiteral("pinnedApps")).toStringList();
}

void DockConfig::setPinnedApps(const QStringList &ids)
{
    m_settings.setValue(QStringLiteral("pinnedApps"), ids);
}
