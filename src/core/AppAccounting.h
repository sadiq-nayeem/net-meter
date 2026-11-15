#pragma once
#include "NetworkTypes.h"
#include <map>

namespace netmeter {
struct AppDelta { std::string id; std::string name; std::string path; std::uint64_t rx = 0, tx = 0; };
struct AppFrame {
    std::string epoch;
    std::uint64_t sequence = 0;
    std::string interfaceId;
    TimePoint timestamp;
    std::chrono::system_clock::time_point utc;
    double seconds = 0;
    bool partial = false;
    bool clockAdjusted = false;
    std::vector<AppDelta> entries;
};
struct AppUsage {
    std::string id, name, path;
    std::uint64_t rx = 0, tx = 0;
    double downloadBps = 0, uploadBps = 0;
    bool rateValid = false, saturated = false;
};
class AppAccounting {
public:
    static constexpr std::size_t maximumApplications = 2048;
    bool consume(const AppFrame& frame);
    void invalidateRates();
    void reset();
    const std::map<std::string, AppUsage>& applications() const { return apps_; }
    bool incomplete() const { return incomplete_; }
private:
    std::map<std::string, AppUsage> apps_;
    std::string epoch_;
    std::uint64_t sequence_ = 0;
    TimePoint last_;
    bool incomplete_ = false;
};
std::uint64_t addCounter(std::uint64_t a, std::uint64_t b, bool& saturated);
}
