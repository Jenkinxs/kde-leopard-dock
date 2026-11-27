#include "processlauncher.h"

#include <QProcess>
#include <QProcessEnvironment>

namespace ProcessLauncher {

bool startDetached(const QString &program,
                   const QStringList &arguments,
                   const QString &workingDirectory,
                   qint64 *pid)
{
    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.remove(QStringLiteral("QT_WAYLAND_SHELL_INTEGRATION"));
    environment.remove(QStringLiteral("QT_QPA_PLATFORM"));
    process.setProcessEnvironment(environment);
    process.setProgram(program);
    process.setArguments(arguments);
    if (!workingDirectory.isEmpty()) {
        process.setWorkingDirectory(workingDirectory);
    }
    return process.startDetached(pid);
}

} // namespace ProcessLauncher
