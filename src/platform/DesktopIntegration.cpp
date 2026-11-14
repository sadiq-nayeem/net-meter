#include "DesktopIntegration.h"
#include <QGuiApplication>

namespace netmeter {
bool supportsClickThrough() {
    return QGuiApplication::platformName() == QStringLiteral("windows");
}
bool isWayland() {
    return QGuiApplication::platformName().startsWith("wayland", Qt::CaseInsensitive);
}
} // namespace netmeter
