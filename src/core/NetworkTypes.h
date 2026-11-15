#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace netmeter {
using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;
using AdapterId = std::string;

struct NetworkCounters {
    AdapterId id;
    std::uint64_t rx = 0;
    std::uint64_t tx = 0;
    TimePoint timestamp;
    // Monotonic uptime including suspend, when supplied by the platform.
    std::chrono::nanoseconds bootTime{};
};

struct NetworkAdapter {
    AdapterId id;
    std::string name;
    bool up = false;
    bool loopback = false;
    std::optional<NetworkCounters> counters;
    std::uint32_t index = 0;
};

struct NetworkSnapshot {
    std::vector<NetworkAdapter> adapters;
    std::optional<AdapterId> primary;
    std::string error;
};

enum class SampleState { Valid, WarmingUp, Unavailable, Disconnected, Paused, Gap, CounterReset, Error };

struct TrafficSample {
    TimePoint timestamp;
    AdapterId adapterId;
    SampleState state = SampleState::Unavailable;
    double downloadBps = 0;
    double uploadBps = 0;
    std::uint64_t rxDelta = 0;
    std::uint64_t txDelta = 0;
    double measuredSeconds = 0;
    bool valid() const { return state == SampleState::Valid; }
};

struct InterfaceSessionStats {
    AdapterId id;
    std::string name;
    std::uint64_t downloaded = 0;
    std::uint64_t uploaded = 0;
    double measuredSeconds = 0;
    double peakDownloadBps = 0;
    double peakUploadBps = 0;
    std::uint64_t validSamples = 0;
};

struct SessionStats {
    std::uint64_t downloaded = 0;
    std::uint64_t uploaded = 0;
    double peakDownloadBps = 0;
    double peakUploadBps = 0;
    double elapsedSeconds = 0;
    double measuredSeconds = 0;
    std::uint64_t validSamples = 0;
    TimePoint started;
    std::vector<InterfaceSessionStats> interfaces;
    bool interfaceBreakdownLimited = false;
};

struct MonitorUpdate {
    TrafficSample sample;
    SessionStats session;
    std::vector<NetworkAdapter> adapters;
    std::string adapterName;
    std::string error;
    // Calendar attribution only. Measurement/rates always use steady_clock.
    std::optional<std::chrono::system_clock::time_point> observedUtc;
};
} // namespace netmeter
