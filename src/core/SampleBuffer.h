#pragma once
#include "NetworkTypes.h"
#include <deque>
#include <algorithm>

namespace netmeter {
class SampleBuffer {
public:
    static constexpr std::size_t capacity = 256;
    static constexpr auto horizon = std::chrono::seconds(60);
    explicit SampleBuffer(std::chrono::seconds retention = horizon, std::size_t limit = capacity)
        : retention_(std::max(retention, std::chrono::seconds(1))), limit_(std::clamp(limit, std::size_t(2), std::size_t(1802))) {}
    void append(const TrafficSample& sample) {
        if (!samples_.empty() && sample.timestamp <= samples_.back().timestamp)
            samples_.clear();
        samples_.push_back(sample);
        while (samples_.size() > limit_ ||
               (!samples_.empty() && sample.timestamp - samples_.front().timestamp > retention_))
            samples_.pop_front();
    }
    const std::deque<TrafficSample>& samples() const { return samples_; }
    void clear() { samples_.clear(); }

private:
    std::deque<TrafficSample> samples_;
    std::chrono::seconds retention_;
    std::size_t limit_;
};
} // namespace netmeter
