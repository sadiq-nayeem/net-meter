#include "SessionTracker.h"
#include <algorithm>
#include <limits>

namespace netmeter {
namespace {
std::uint64_t addSaturated(std::uint64_t a, std::uint64_t b) {
    return b > std::numeric_limits<std::uint64_t>::max() - a ? std::numeric_limits<std::uint64_t>::max() : a + b;
}
} // namespace
SessionTracker::SessionTracker(TimePoint now) : start_(now) {}
void SessionTracker::add(const TrafficSample& sample) {
    if (!sample.valid())
        return;
    stats_.downloaded = addSaturated(stats_.downloaded, sample.rxDelta);
    stats_.uploaded = addSaturated(stats_.uploaded, sample.txDelta);
    stats_.peakDownloadBps = std::max(stats_.peakDownloadBps, sample.downloadBps);
    stats_.peakUploadBps = std::max(stats_.peakUploadBps, sample.uploadBps);
}
void SessionTracker::reset(TimePoint now) {
    start_ = now;
    stats_ = {};
}
SessionStats SessionTracker::stats(TimePoint now) const {
    auto result = stats_;
    result.elapsedSeconds = std::max(0.0, std::chrono::duration<double>(now - start_).count());
    return result;
}
} // namespace netmeter
