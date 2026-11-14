#include "SamplingEngine.h"
#include <algorithm>
#include <utility>

namespace netmeter {
void SamplingEngine::configure(AdapterId manualId, int intervalMs) {
    intervalMs = std::clamp(intervalMs, 500, 2000);
    if (manualId == manualId_ && intervalMs == intervalMs_)
        return;
    manualId_ = std::move(manualId);
    intervalMs_ = intervalMs;
    rates_.setMaximumGap(std::chrono::milliseconds(std::max(5000, intervalMs * 3)));
}
void SamplingEngine::setPaused(bool paused) {
    if (paused_ != paused) {
        paused_ = paused;
        rates_.reset();
    }
}
void SamplingEngine::resetSession(TimePoint now) {
    session_.reset(now);
    rates_.reset();
}
MonitorUpdate SamplingEngine::process(NetworkSnapshot snapshot, TimePoint now) {
    MonitorUpdate update;
    update.sample.timestamp = now;
    update.error = snapshot.error;
    const auto* adapter = AdapterSelector::select(snapshot, manualId_);
    if (adapter) {
        update.adapterName = adapter->name;
        update.sample.adapterId = adapter->id;
    } else {
        update.sample.adapterId = manualId_;
    }

    if (paused_)
        update.sample.state = SampleState::Paused;
    else if (!snapshot.error.empty())
        update.sample.state = SampleState::Error;
    else if (!adapter)
        update.sample.state = SampleState::Unavailable;
    else if (!adapter->up)
        update.sample.state = SampleState::Disconnected;
    else if (!adapter->counters || adapter->counters->id != adapter->id)
        update.sample.state = SampleState::Unavailable;
    else
        update.sample = rates_.consume(*adapter->counters);

    if (update.sample.state != SampleState::Valid && update.sample.state != SampleState::WarmingUp &&
        update.sample.state != SampleState::Gap && update.sample.state != SampleState::CounterReset)
        rates_.reset();
    session_.add(update.sample, update.adapterName);
    update.session = session_.stats(now);
    update.adapters = std::move(snapshot.adapters);
    return update;
}
} // namespace netmeter
