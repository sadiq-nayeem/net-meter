#include "HistoryTypes.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace netmeter {
std::vector<HistoryBucket> splitHistoryInterval(const HistoryInterval& interval) {
    if (interval.measuredMs <= 0 || interval.measuredMs > 60000
        || interval.endUtcMs < std::numeric_limits<qint64>::min() + interval.measuredMs)
        throw std::invalid_argument("Invalid measured history interval");
    const auto start = interval.endUtcMs - interval.measuredMs;
    if (start < std::numeric_limits<qint64>::min() + 60000)
        throw std::invalid_argument("History timestamp is outside the supported range");
    auto position = start;
    std::uint64_t previousRx = 0, previousTx = 0;
    std::vector<HistoryBucket> result;
    // Exact cumulative integer allocation, without uint64 multiplication overflow.
    const auto portion = [&](std::uint64_t value, qint64 elapsed) {
        const auto total = static_cast<std::uint64_t>(interval.measuredMs);
        const auto part = static_cast<std::uint64_t>(elapsed);
        return (value / total) * part + (value % total) * part / total;
    };
    while (position < interval.endUtcMs) {
        const auto remainder = (position % 60000 + 60000) % 60000;
        const auto length = std::min(interval.endUtcMs - position, 60000 - remainder);
        const auto end = position + length;
        const auto rx = portion(interval.downloaded, end - start);
        const auto tx = portion(interval.uploaded, end - start);
        result.push_back({position - remainder, length, rx - previousRx, tx - previousTx});
        previousRx = rx; previousTx = tx; position = end;
    }
    return result;
}
} // namespace netmeter
