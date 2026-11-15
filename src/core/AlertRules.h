#pragma once
#include "NetworkTypes.h"
#include <optional>
namespace netmeter {
struct SpeedAlertOptions { double downloadBps = 0, uploadBps = 0, sustainedSeconds = 5, cooldownSeconds = 60; bool disconnect = false; };
enum class TrafficAlert { Download, Upload, Disconnected };
class AlertRules {
public:
    void configure(SpeedAlertOptions options);
    std::vector<TrafficAlert> receive(const TrafficSample& sample, TimePoint now);
private:
    SpeedAlertOptions options_;
    double down_ = 0, up_ = 0;
    TimePoint last_{};
    std::string interface_;
    std::optional<TimePoint> disconnected_;
    std::optional<TimePoint> sent_[3];
};
}
