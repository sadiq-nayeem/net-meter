#pragma once
#include "AdapterSelector.h"
#include "RateCalculator.h"
#include "SessionTracker.h"

namespace netmeter {
class SamplingEngine {
public:
    void configure(AdapterId manualId, int intervalMs);
    void setPaused(bool paused);
    void resetSession(TimePoint now);
    MonitorUpdate process(NetworkSnapshot snapshot, TimePoint now);
    bool paused() const { return paused_; }

private:
    AdapterId manualId_;
    int intervalMs_ = 1000;
    bool paused_ = false;
    RateCalculator rates_;
    SessionTracker session_;
};
} // namespace netmeter
