#include "TrafficSampler.h"
#include <algorithm>
#include <exception>

namespace netmeter {
TrafficSampler::TrafficSampler(std::unique_ptr<INetworkProvider> provider) : provider_(std::move(provider)) {}
void TrafficSampler::start() {
    timer_ = new QTimer(this);
    timer_->setTimerType(Qt::PreciseTimer);
    connect(timer_, &QTimer::timeout, this, &TrafficSampler::tick);
    timer_->start(intervalMs_);
    tick();
}
void TrafficSampler::configure(const QString& adapterId, int intervalMs) {
    intervalMs_ = std::clamp(intervalMs, 500, 2000);
    engine_.configure(adapterId.toStdString(), intervalMs_);
    if (timer_)
        timer_->start(intervalMs_);
}
void TrafficSampler::setPaused(bool paused) {
    engine_.setPaused(paused);
    tick();
}
void TrafficSampler::resetSession() {
    engine_.resetSession(Clock::now());
    tick();
}
void TrafficSampler::tick() {
    NetworkSnapshot snapshot;
    try {
        snapshot = provider_->snapshot();
    } catch (const std::exception& error) {
        snapshot.error = error.what();
    }
    auto update = engine_.process(std::move(snapshot), Clock::now());
    const auto steady = Clock::now();
    update.observedUtc = std::chrono::system_clock::now()
        - std::chrono::duration_cast<std::chrono::system_clock::duration>(steady - update.sample.timestamp);
    emit updated(update);
}
} // namespace netmeter
