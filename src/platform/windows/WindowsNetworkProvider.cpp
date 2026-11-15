#include "WindowsNetworkProvider.h"

#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <algorithm>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>

namespace netmeter {
namespace {
struct MibDeleter {
    void operator()(void* table) const { FreeMibTable(table); }
};
std::string utf8(const wchar_t* value) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1)
        return {};
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value, -1, result.data(), size, nullptr, nullptr);
    result.pop_back();
    return result;
}
AdapterId identity(const GUID& guid) {
    char value[64]{};
    std::snprintf(value, sizeof(value), "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  static_cast<unsigned long>(guid.Data1), guid.Data2, guid.Data3,
                  guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
                  guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
    return value;
}
} // namespace

NetworkSnapshot WindowsNetworkProvider::snapshot() {
    NetworkSnapshot result;
    MIB_IF_TABLE2* rawTable = nullptr;
    const auto status = GetIfTable2(&rawTable);
    std::unique_ptr<MIB_IF_TABLE2, MibDeleter> table(rawTable);
    if (status != NO_ERROR) {
        result.error = "GetIfTable2 failed (Windows error " + std::to_string(status) + ")";
        return result;
    }
    const auto timestamp = Clock::now();
    const auto bootTime = std::chrono::milliseconds(GetTickCount64());
    std::map<ULONG64, AdapterId> operational;
    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const auto& row = table->Table[i];
        NetworkAdapter adapter;
        adapter.id = identity(row.InterfaceGuid);
        adapter.index = row.InterfaceIndex;
        adapter.name = utf8(row.Alias);
        if (adapter.name.empty())
            adapter.name = utf8(row.Description);
        adapter.up = row.OperStatus == IfOperStatusUp;
        adapter.loopback = row.Type == IF_TYPE_SOFTWARE_LOOPBACK;
        adapter.counters = NetworkCounters{adapter.id, row.InOctets, row.OutOctets, timestamp, bootTime};
        if (adapter.up && !adapter.loopback)
            operational.emplace(row.InterfaceLuid.Value, adapter.id);
        result.adapters.push_back(std::move(adapter));
    }

    MIB_IPFORWARD_TABLE2* rawRoutes = nullptr;
    const auto routeStatus = GetIpForwardTable2(AF_UNSPEC, &rawRoutes);
    std::unique_ptr<MIB_IPFORWARD_TABLE2, MibDeleter> routes(rawRoutes);
    std::uint64_t bestMetric = std::numeric_limits<std::uint64_t>::max();
    if (routeStatus == NO_ERROR) {
        for (ULONG i = 0; i < routes->NumEntries; ++i) {
            const auto& route = routes->Table[i];
            if (route.DestinationPrefix.PrefixLength != 0 || route.Loopback || route.ValidLifetime == 0)
                continue;
            const auto found = operational.find(route.InterfaceLuid.Value);
            if (found == operational.end())
                continue;
            MIB_IPINTERFACE_ROW interfaceRow{};
            InitializeIpInterfaceEntry(&interfaceRow);
            interfaceRow.Family = route.DestinationPrefix.Prefix.si_family;
            interfaceRow.InterfaceLuid = route.InterfaceLuid;
            if (GetIpInterfaceEntry(&interfaceRow) != NO_ERROR)
                continue;
            const auto metric = static_cast<std::uint64_t>(route.Metric) + interfaceRow.Metric;
            if (metric < bestMetric || (metric == bestMetric && (!result.primary || found->second < *result.primary))) {
                bestMetric = metric;
                result.primary = found->second;
            }
        }
    }
    std::sort(result.adapters.begin(), result.adapters.end(), [](const auto& a, const auto& b) {
        return a.name == b.name ? a.id < b.id : a.name < b.name;
    });
    return result;
}
std::unique_ptr<INetworkProvider> makeNetworkProvider() {
    return std::make_unique<WindowsNetworkProvider>();
}
} // namespace netmeter
