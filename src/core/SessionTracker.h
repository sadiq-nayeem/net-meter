#pragma once
#include "NetworkTypes.h"

namespace netmeter {
class SessionTracker {
public:
    explicit SessionTracker(TimePoint now = Clock::now());
    void add(const TrafficSample& sample);
    void reset(TimePoint now);
    SessionStats stats(TimePoint now) const;

private:
    TimePoint start_;
    SessionStats stats_;
};
} // namespace netmeter
