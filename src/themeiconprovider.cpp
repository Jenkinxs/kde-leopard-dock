#include "themeiconprovider.h"

#include <QFileInfo>
#include <QIcon>
#include <QImage>
#include <QPixmap>

ThemeIconProvider::ThemeIconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage ThemeIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QString iconName = id;
    int pixelSize = 256;
    if (requestedSize.isValid()) {
        pixelSize = qBound(32, qMax(requestedSize.width(), requestedSize.height()), 512);
    }

    QIcon icon;
    if (iconName.startsWith(QLatin1Char('/'))) {
        icon = QIcon(iconName);
    } else {
        icon = QIcon::fromTheme(iconName);
        if (icon.isNull() && iconName.contains(QLatin1Char('.'))) {
            // Some desktop files include the file extension in the Icon key.
            icon = QIcon::fromTheme(QFileInfo(iconName).completeBaseName());
        }
    }
    if (icon.isNull()) {
        icon = QIcon::fromTheme(QStringLiteral("application-x-executable"));
    }

    QPixmap pixmap = icon.pixmap(QSize(pixelSize, pixelSize), 1.0);
    if (pixmap.isNull()) {
        QImage empty(pixelSize, pixelSize, QImage::Format_ARGB32_Premultiplied);
        empty.fill(Qt::transparent);
        if (size) {
            *size = empty.size();
        }
        return empty;
    }

    if (size) {
        *size = pixmap.size();
    }
    return pixmap.toImage();
}
