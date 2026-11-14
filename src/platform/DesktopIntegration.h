#pragma once
#include <QString>

namespace netmeter {
bool isWayland();
bool supportsClickThrough();
bool autostartEnabled();
// Empty string means success. Writes only the current user's startup mechanism.
QString setAutostartEnabled(bool enabled);
} // namespace netmeter
