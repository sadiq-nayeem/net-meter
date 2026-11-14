#include "platform/DesktopIntegration.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace netmeter {
namespace {
QString startupPath() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/autostart/netmeter.desktop";
}
}
bool autostartEnabled() {
    QFile entry(startupPath());
    if (!entry.open(QIODevice::ReadOnly)) return false;
    const auto contents = entry.readAll();
    return !contents.contains("Hidden=true") && !contents.contains("X-GNOME-Autostart-enabled=false");
}
QString setAutostartEnabled(bool enabled) {
    const auto path = startupPath();
    if (!enabled)
        return !QFile::exists(path) || QFile::remove(path) ? QString() : QStringLiteral("Could not remove your login startup entry.");
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return QStringLiteral("Could not create your autostart directory.");
    auto executable = qEnvironmentVariable("APPIMAGE");
    if (executable.isEmpty()) executable = QCoreApplication::applicationFilePath();
    if (executable.contains('=') || executable.contains('\n') || executable.contains('\r'))
        return QStringLiteral("This executable path cannot be represented in a desktop startup entry.");
    // Desktop Entry Exec has its own quoting rules, separate from a shell.
    executable.replace('\\', "\\\\").replace('"', "\\\"").replace('`', "\\`").replace('$', "\\$").replace('%', "%%");
    // String-value escaping is applied before Exec argument unquoting by launchers.
    executable.replace('\\', "\\\\");
    const auto contents = QString("[Desktop Entry]\nType=Application\nName=NetMeter\nExec=\"%1\"\nIcon=netmeter\nTerminal=false\n").arg(executable).toUtf8();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit())
        return QStringLiteral("Could not save your login startup entry.");
    return {};
}
} // namespace netmeter
