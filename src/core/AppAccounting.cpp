#include "AppAccounting.h"
#include <cmath>
#include <limits>

namespace netmeter {
std::uint64_t addCounter(std::uint64_t a, std::uint64_t b, bool& saturated) {
    if (b > std::numeric_limits<std::uint64_t>::max() - a) { saturated = true; return std::numeric_limits<std::uint64_t>::max(); }
    return a + b;
}
void AppAccounting::invalidateRates() { for (auto& entry : apps_) entry.second.rateValid = false; }
void AppAccounting::reset() { apps_.clear(); epoch_.clear(); sequence_ = 0; last_ = {}; incomplete_ = false; }
bool AppAccounting::consume(const AppFrame& frame) {
    if (frame.epoch.empty() || frame.interfaceId.empty() || !frame.sequence || !std::isfinite(frame.seconds)
        || frame.seconds <= 0 || frame.seconds > 5 || frame.entries.size() > maximumApplications) {
        incomplete_ = true; invalidateRates(); return false;
    }
    if (frame.epoch == epoch_ && (frame.sequence <= sequence_ || frame.timestamp <= last_)) return false;
    if (frame.epoch == epoch_ && frame.sequence != sequence_ + 1) incomplete_ = true;
    epoch_ = frame.epoch; sequence_ = frame.sequence; last_ = frame.timestamp;
    incomplete_ = incomplete_ || frame.partial;
    for (auto& entry : apps_) { entry.second.downloadBps = 0; entry.second.uploadBps = 0; entry.second.rateValid = !frame.partial; }
    for (const auto& delta : frame.entries) {
        if (delta.id.empty()) { incomplete_ = true; continue; }
        auto id = delta.id;
        if (!apps_.contains(id) && apps_.size() >= maximumApplications - 1) { id = "_overflow"; incomplete_ = true; }
        auto& row = apps_[id]; row.id = id;
        row.name = id == "_overflow" ? "Other applications (limit reached)" : delta.name;
        row.path = id == "_overflow" ? std::string() : delta.path;
        row.rx = addCounter(row.rx, delta.rx, row.saturated); row.tx = addCounter(row.tx, delta.tx, row.saturated);
        row.downloadBps += static_cast<double>(delta.rx) / frame.seconds;
        row.uploadBps += static_cast<double>(delta.tx) / frame.seconds;
        row.rateValid = !frame.partial;
        incomplete_ = incomplete_ || row.saturated;
    }
    return true;
}
} // namespace netmeter
