#include "RateCalculator.h"
#include <algorithm>

namespace netmeter {
RateCalculator::RateCalculator(std::chrono::milliseconds gap) : maximumGap_(gap) {}
void RateCalculator::reset() { previous_.reset(); }
void RateCalculator::setMaximumGap(std::chrono::milliseconds gap) {
    maximumGap_ = std::max(gap, std::chrono::milliseconds(1));
    reset();
}

TrafficSample RateCalculator::consume(const NetworkCounters& current) {
    TrafficSample sample;
    sample.timestamp = current.timestamp;
    sample.adapterId = current.id;
    sample.state = SampleState::WarmingUp;
    const auto previous = previous_;
    previous_ = current;
    if (!previous || previous->id != current.id)
        return sample;

    const auto elapsed = current.timestamp - previous->timestamp;
    if (current.bootTime.count() > 0 && previous->bootTime.count() > 0 &&
        (current.bootTime < previous->bootTime ||
         current.bootTime - previous->bootTime - elapsed > std::chrono::seconds(1))) {
        sample.state = SampleState::Gap;
        return sample;
    }
    if (elapsed <= Clock::duration::zero() || elapsed > maximumGap_) {
        sample.state = SampleState::Gap;
        return sample;
    }
    if (current.rx < previous->rx || current.tx < previous->tx) {
        sample.state = SampleState::CounterReset;
        return sample;
    }
    const double seconds = std::chrono::duration<double>(elapsed).count();
    sample.state = SampleState::Valid;
    sample.measuredSeconds = seconds;
    sample.rxDelta = current.rx - previous->rx;
    sample.txDelta = current.tx - previous->tx;
    sample.downloadBps = static_cast<double>(sample.rxDelta) / seconds;
    sample.uploadBps = static_cast<double>(sample.txDelta) / seconds;
    return sample;
}
} // namespace netmeter
