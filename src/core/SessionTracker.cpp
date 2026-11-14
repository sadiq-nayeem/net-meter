#include "SessionTracker.h"
#include <algorithm>
#include <limits>
#include <cmath>
#include <iterator>

namespace netmeter {
namespace {
std::uint64_t addSaturated(std::uint64_t a, std::uint64_t b) {
    return b > std::numeric_limits<std::uint64_t>::max() - a ? std::numeric_limits<std::uint64_t>::max() : a + b;
}
} // namespace
SessionTracker::SessionTracker(TimePoint now) : start_(now) {}
void SessionTracker::add(const TrafficSample& sample, const std::string& adapterName) {
    if (!sample.valid())
        return;
    stats_.downloaded = addSaturated(stats_.downloaded, sample.rxDelta);
    stats_.uploaded = addSaturated(stats_.uploaded, sample.txDelta);
    stats_.peakDownloadBps = std::max(stats_.peakDownloadBps, sample.downloadBps);
    stats_.peakUploadBps = std::max(stats_.peakUploadBps, sample.uploadBps);
    const double measured = std::isfinite(sample.measuredSeconds) && sample.measuredSeconds > 0
        ? sample.measuredSeconds : 0;
    stats_.measuredSeconds += measured;
    stats_.validSamples = addSaturated(stats_.validSamples, 1);
    auto found = std::find_if(stats_.interfaces.begin(), stats_.interfaces.end(), [&](const auto& entry) {
        return entry.id == sample.adapterId;
    });
    if (found == stats_.interfaces.end()) {
        if (stats_.interfaces.size() >= maximumInterfaces) {
            stats_.interfaceBreakdownLimited = true;
            return;
        }
        stats_.interfaces.push_back({});
        found = std::prev(stats_.interfaces.end());
        found->id = sample.adapterId;
    }
    if (!adapterName.empty()) found->name = adapterName;
    found->downloaded = addSaturated(found->downloaded, sample.rxDelta);
    found->uploaded = addSaturated(found->uploaded, sample.txDelta);
    found->measuredSeconds += measured;
    found->peakDownloadBps = std::max(found->peakDownloadBps, sample.downloadBps);
    found->peakUploadBps = std::max(found->peakUploadBps, sample.uploadBps);
    found->validSamples = addSaturated(found->validSamples, 1);
}
void SessionTracker::reset(TimePoint now) {
    start_ = now;
    stats_ = {};
}
SessionStats SessionTracker::stats(TimePoint now) const {
    auto result = stats_;
    result.started = start_;
    result.elapsedSeconds = std::max(0.0, std::chrono::duration<double>(now - start_).count());
    return result;
}
} // namespace netmeter
