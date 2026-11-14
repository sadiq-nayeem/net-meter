#include "NetworkTypes.h"
#include "UnitFormatter.h"
#include <array>
#include <cmath>

namespace netmeter {
namespace {
QString format(double value, const std::array<const char*, 6>& units, double base) {
    if (!std::isfinite(value) || value < 0)
        return QStringLiteral("—");
    std::size_t index = 0;
    while (value >= base && index + 1 < units.size()) {
        value /= base;
        ++index;
    }
    return QStringLiteral("%1 %2").arg(value, 0, 'f', index == 0 ? 0 : (value < 10 ? 2 : 1))
        .arg(QString::fromLatin1(units[index]));
}
} // namespace
QString formatRate(double bps, bool bits) {
    if (bits)
        return format(bps * 8, {"bit/s", "kbit/s", "Mbit/s", "Gbit/s", "Tbit/s", "Pbit/s"}, 1000);
    return format(bps, {"B/s", "KiB/s", "MiB/s", "GiB/s", "TiB/s", "PiB/s"}, 1024);
}
QString formatBytes(double bytes) {
    return format(bytes, {"B", "KiB", "MiB", "GiB", "TiB", "PiB"}, 1024);
}
QString sampleStateText(SampleState state) {
    switch (state) {
    case SampleState::Valid: return QStringLiteral("Connected");
    case SampleState::WarmingUp: return QStringLiteral("Measuring…");
    case SampleState::Unavailable: return QStringLiteral("Interface unavailable");
    case SampleState::Disconnected: return QStringLiteral("Disconnected");
    case SampleState::Paused: return QStringLiteral("Paused");
    case SampleState::Gap: return QStringLiteral("Sampling gap · measuring again");
    case SampleState::CounterReset: return QStringLiteral("Counters reset · measuring again");
    case SampleState::Error: return QStringLiteral("Cannot read network counters");
    }
    return {};
}
} // namespace netmeter
