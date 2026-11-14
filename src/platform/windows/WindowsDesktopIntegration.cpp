#include "platform/DesktopIntegration.h"
#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace netmeter {
namespace {
const QString runKey = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
}
bool autostartEnabled() {
    QSettings startup(runKey, QSettings::NativeFormat);
    return startup.contains("NetMeter");
}
QString setAutostartEnabled(bool enabled) {
    QSettings startup(runKey, QSettings::NativeFormat);
    if (enabled)
        startup.setValue("NetMeter", '"' + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + '"');
    else
        startup.remove("NetMeter");
    startup.sync();
    return startup.status() == QSettings::NoError ? QString() : QStringLiteral("Could not update your Windows login startup entry.");
}
} // namespace netmeter
