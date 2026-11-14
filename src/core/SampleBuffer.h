#pragma once
#include "NetworkTypes.h"
#include <deque>

namespace netmeter {
class SampleBuffer {
public:
    static constexpr std::size_t capacity = 256;
    static constexpr auto horizon = std::chrono::seconds(60);
    void append(const TrafficSample& sample) {
        if (!samples_.empty() && sample.timestamp <= samples_.back().timestamp)
            samples_.clear();
        samples_.push_back(sample);
        while (samples_.size() > capacity ||
               (!samples_.empty() && sample.timestamp - samples_.front().timestamp > horizon))
            samples_.pop_front();
    }
    const std::deque<TrafficSample>& samples() const { return samples_; }
    void clear() { samples_.clear(); }

private:
    std::deque<TrafficSample> samples_;
};
} // namespace netmeter
