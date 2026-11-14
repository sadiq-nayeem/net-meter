#include "DesktopIntegration.h"
#include <QGuiApplication>

namespace netmeter {
bool isWayland() {
    return QGuiApplication::platformName().startsWith("wayland", Qt::CaseInsensitive);
}
} // namespace netmeter
