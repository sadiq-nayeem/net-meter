#include "AlertRules.h"
#include <algorithm>
#include <cmath>
namespace netmeter {
void AlertRules::configure(SpeedAlertOptions options) {
    options_ = options;
    options_.sustainedSeconds = std::clamp(options.sustainedSeconds,1.0,300.0);
    options_.cooldownSeconds = std::clamp(options.cooldownSeconds,60.0,3600.0);
    down_ = up_ = 0; disconnected_.reset(); last_ = {};
}
std::vector<TrafficAlert> AlertRules::receive(const TrafficSample& sample, TimePoint now) {
    std::vector<TrafficAlert> result;
    if (sample.timestamp <= last_) return result;
    const bool continuity = last_ != TimePoint{} && sample.timestamp-last_ <= std::chrono::seconds(5) && sample.adapterId == interface_;
    last_ = sample.timestamp; interface_ = sample.adapterId;
    if (!continuity) { down_ = up_ = 0; disconnected_.reset(); }
    const auto send = [&](TrafficAlert alert) {
        const auto index = static_cast<int>(alert);
        if (!sent_[index] || std::chrono::duration<double>(now-*sent_[index]).count() >= options_.cooldownSeconds) {
            result.push_back(alert); sent_[index] = now;
        }
    };
    if (std::abs(std::chrono::duration<double>(now-sample.timestamp).count()) > 5) { down_=up_=0; disconnected_.reset(); return result; }
    if (sample.state == SampleState::Disconnected || sample.state == SampleState::Unavailable) {
        down_=up_=0;
        if (!disconnected_) disconnected_ = sample.timestamp;
        if (options_.disconnect && sample.timestamp-*disconnected_ >= std::chrono::seconds(5)) send(TrafficAlert::Disconnected);
        return result;
    }
    disconnected_.reset();
    if (!sample.valid() || !std::isfinite(sample.measuredSeconds) || sample.measuredSeconds <= 0 || sample.measuredSeconds > 5) { down_=up_=0; return result; }
    down_ = options_.downloadBps > 0 && sample.downloadBps >= options_.downloadBps ? down_ + sample.measuredSeconds : 0;
    up_ = options_.uploadBps > 0 && sample.uploadBps >= options_.uploadBps ? up_ + sample.measuredSeconds : 0;
    if (down_ >= options_.sustainedSeconds) { send(TrafficAlert::Download); down_=0; }
    if (up_ >= options_.sustainedSeconds) { send(TrafficAlert::Upload); up_=0; }
    return result;
}
}
