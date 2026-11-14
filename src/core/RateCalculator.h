#pragma once
#include "NetworkTypes.h"

namespace netmeter {
class RateCalculator {
public:
    explicit RateCalculator(std::chrono::milliseconds maximumGap = std::chrono::seconds(5));
    TrafficSample consume(const NetworkCounters& counters);
    void reset();
    void setMaximumGap(std::chrono::milliseconds gap);

private:
    std::optional<NetworkCounters> previous_;
    std::chrono::milliseconds maximumGap_;
};
} // namespace netmeter
