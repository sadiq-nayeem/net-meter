#include "Stopwatch.h"
#include "AppAccounting.h"
#include <algorithm>
#include <cmath>
namespace netmeter {
void Stopwatch::start(TimePoint now) { if (!running_) { began_ = now; running_ = true; } }
StopwatchReading Stopwatch::reading(TimePoint now) const {
    auto result = reading_;
    if (running_) result.elapsed += std::max(0.0,std::chrono::duration<double>(now-began_).count());
    return result;
}
void Stopwatch::pause(TimePoint now) { if (running_) { reading_ = reading(now); running_ = false; } }
void Stopwatch::reset() { reading_ = {}; began_ = {}; last_ = {}; running_ = false; laps_.clear(); }
void Stopwatch::receive(const TrafficSample& sample) {
    if (sample.timestamp <= last_) return;
    last_ = sample.timestamp;
    if (!running_ || !sample.valid() || !std::isfinite(sample.measuredSeconds) || sample.measuredSeconds <= 0 || sample.measuredSeconds > 5) return;
    const auto duration = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(sample.measuredSeconds));
    if (sample.timestamp - duration < began_) return;
    reading_.rx = addCounter(reading_.rx,sample.rxDelta,reading_.saturated);
    reading_.tx = addCounter(reading_.tx,sample.txDelta,reading_.saturated);
    reading_.measured += sample.measuredSeconds;
}
void Stopwatch::lap(TimePoint now) { if (laps_.size() == 32) laps_.pop_front(); laps_.push_back(reading(now)); }
}
