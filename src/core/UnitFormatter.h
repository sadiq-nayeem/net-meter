#pragma once
#include "NetworkTypes.h"
#include <QString>

namespace netmeter {
QString formatRate(double bytesPerSecond, bool bits = false);
QString formatBytes(double bytes);
QString sampleStateText(SampleState state);
} // namespace netmeter
