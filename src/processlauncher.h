#pragma once

#include <QString>
#include <QStringList>

namespace ProcessLauncher {

/**
 * Start a detached child with a cleaned environment.
 *
 * LayerShellQt::Shell::useLayerShell() exports QT_WAYLAND_SHELL_INTEGRATION
 * into our own environment. If children inherit that variable, their windows
 * become layer-shell surfaces instead of ordinary windows (no decorations,
 * often covering the whole screen), so strip it before launching anything.
 */
bool startDetached(const QString &program,
                   const QStringList &arguments,
                   const QString &workingDirectory = QString(),
                   qint64 *pid = nullptr);

} // namespace ProcessLauncher
