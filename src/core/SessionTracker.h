#pragma once
#include "NetworkTypes.h"

namespace netmeter {
class SessionTracker {
public:
    explicit SessionTracker(TimePoint now = Clock::now());
    static constexpr std::size_t maximumInterfaces = 128;
    void add(const TrafficSample& sample, const std::string& adapterName = {});
    void reset(TimePoint now);
    SessionStats stats(TimePoint now) const;

private:
    TimePoint start_;
    SessionStats stats_;
};
} // namespace netmeter
