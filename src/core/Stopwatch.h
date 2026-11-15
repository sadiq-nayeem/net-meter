#pragma once
#include "NetworkTypes.h"
#include <deque>
namespace netmeter {
struct StopwatchReading { double elapsed = 0, measured = 0; std::uint64_t rx = 0, tx = 0; bool saturated = false; };
class Stopwatch {
public:
    void start(TimePoint now);
    void pause(TimePoint now);
    void reset();
    void receive(const TrafficSample& sample);
    StopwatchReading reading(TimePoint now) const;
    void lap(TimePoint now);
    bool running() const { return running_; }
    const std::deque<StopwatchReading>& laps() const { return laps_; }
private:
    StopwatchReading reading_;
    std::deque<StopwatchReading> laps_;
    TimePoint began_{}, last_{};
    bool running_ = false;
};
}
