#include "LinuxNetworkProvider.h"

#include <linux/if.h>
#include <linux/if_link.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <sys/socket.h>
#include <unistd.h>
#include <time.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>

namespace netmeter {
namespace {
class RouteSocket {
public:
    RouteSocket() : fd_(socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE)) {
        if (fd_ < 0)
            throw std::runtime_error("Cannot open rtnetlink socket: " + std::string(std::strerror(errno)));
        sockaddr_nl address{};
        address.nl_family = AF_NETLINK;
        timeval timeout{0, 250000};
        if (bind(fd_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
            setsockopt(fd_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
            const std::string error = std::strerror(errno);
            close(fd_);
            fd_ = -1;
            throw std::runtime_error("Cannot configure rtnetlink: " + error);
        }
    }
    ~RouteSocket() { if (fd_ >= 0) close(fd_); }
    RouteSocket(const RouteSocket&) = delete;
    RouteSocket& operator=(const RouteSocket&) = delete;

    void dump(unsigned short type, const std::function<void(const nlmsghdr*)>& visitor) {
        struct Request { nlmsghdr header; rtgenmsg body; } request{};
        request.header.nlmsg_len = NLMSG_LENGTH(sizeof(rtgenmsg));
        request.header.nlmsg_type = type;
        request.header.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
        request.header.nlmsg_seq = ++sequence_;
        request.body.rtgen_family = AF_UNSPEC;
        sockaddr_nl kernel{};
        kernel.nl_family = AF_NETLINK;
        if (sendto(fd_, &request, request.header.nlmsg_len, 0, reinterpret_cast<sockaddr*>(&kernel), sizeof(kernel)) < 0)
            throw std::runtime_error("rtnetlink request failed");
        const auto deadline = Clock::now() + std::chrono::seconds(1);
        // One kernel message must fit; truncation is a failed snapshot, never partial accounting.
        alignas(std::max_align_t) std::array<char, 65536> buffer{};
        for (int batch = 0; batch < 256 && Clock::now() < deadline; ++batch) {
            sockaddr_nl sender{};
            iovec vector{buffer.data(), buffer.size()};
            msghdr message{};
            message.msg_name = &sender;
            message.msg_namelen = sizeof(sender);
            message.msg_iov = &vector;
            message.msg_iovlen = 1;
            const auto received = recvmsg(fd_, &message, 0);
            if (received < 0 && errno == EINTR)
                continue;
            if (received <= 0 || (message.msg_flags & MSG_TRUNC))
                throw std::runtime_error("Incomplete rtnetlink dump (timeout or truncated response)");
            if (sender.nl_pid != 0)
                continue;
            int remaining = static_cast<int>(received);
            for (auto* header = reinterpret_cast<nlmsghdr*>(buffer.data());
                 remaining >= 0 && NLMSG_OK(header, static_cast<unsigned int>(remaining));
                 header = NLMSG_NEXT(header, remaining)) {
                if (header->nlmsg_seq != sequence_)
                    continue;
                if (header->nlmsg_flags & NLM_F_DUMP_INTR)
                    throw std::runtime_error("rtnetlink dump interrupted by a network change");
                if (header->nlmsg_type == NLMSG_ERROR) {
                    if (header->nlmsg_len < NLMSG_LENGTH(sizeof(nlmsgerr)))
                        throw std::runtime_error("Malformed rtnetlink error");
                    nlmsgerr error{};
                    std::memcpy(&error, NLMSG_DATA(header), sizeof(error));
                    if (error.error != 0)
                        throw std::runtime_error("rtnetlink error " + std::to_string(error.error));
                    continue;
                }
                if (header->nlmsg_type == NLMSG_DONE) {
                    if (header->nlmsg_len >= NLMSG_LENGTH(sizeof(int))) {
                        int status = 0;
                        std::memcpy(&status, NLMSG_DATA(header), sizeof(status));
                        if (status != 0)
                            throw std::runtime_error("rtnetlink dump failed");
                    }
                    return;
                }
                visitor(header);
            }
            if (remaining != 0)
                throw std::runtime_error("Malformed rtnetlink message length");
        }
        throw std::runtime_error("rtnetlink dump exceeded its time/size limit");
    }
private:
    int fd_;
    unsigned sequence_ = 0;
};
template <typename T> bool readAttribute(const rtattr* attribute, T& target) {
    if (RTA_PAYLOAD(attribute) < sizeof(T))
        return false;
    std::memcpy(&target, RTA_DATA(attribute), sizeof(T));
    return true;
}
} // namespace

NetworkSnapshot LinuxNetworkProvider::snapshot() {
    NetworkSnapshot snapshot;
    try {
        RouteSocket socket;
        std::map<int, AdapterId> indices;
        socket.dump(RTM_GETLINK, [&](const nlmsghdr* header) {
            if (header->nlmsg_type != RTM_NEWLINK || header->nlmsg_len < NLMSG_LENGTH(sizeof(ifinfomsg)))
                return;
            const auto* info = static_cast<const ifinfomsg*>(NLMSG_DATA(header));
            NetworkAdapter adapter;
            adapter.index = info->ifi_index;
            unsigned char state = (info->ifi_flags & IFF_RUNNING) ? IF_OPER_UP : IF_OPER_DOWN;
            std::string address;
            std::optional<rtnl_link_stats64> counters;
            int length = IFLA_PAYLOAD(header);
            for (auto* attr = IFLA_RTA(info); RTA_OK(attr, length); attr = RTA_NEXT(attr, length)) {
                switch (attr->rta_type) {
                case IFLA_IFNAME: {
                    const auto* name = static_cast<const char*>(RTA_DATA(attr));
                    adapter.name.assign(name, strnlen(name, RTA_PAYLOAD(attr)));
                    break;
                }
                case IFLA_OPERSTATE: readAttribute(attr, state); break;
                case IFLA_ADDRESS: {
                    std::ostringstream text;
                    const auto* bytes = static_cast<const unsigned char*>(RTA_DATA(attr));
                    for (std::size_t i = 0; i < RTA_PAYLOAD(attr); ++i)
                        text << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(bytes[i]);
                    address = text.str();
                    break;
                }
                case IFLA_STATS64:
                    if (RTA_PAYLOAD(attr) >= offsetof(rtnl_link_stats64, tx_bytes) + sizeof(std::uint64_t)) {
                        rtnl_link_stats64 value{};
                        std::memcpy(&value, RTA_DATA(attr), std::min(sizeof(value), static_cast<std::size_t>(RTA_PAYLOAD(attr))));
                        counters = value;
                    }
                    break;
                default: break;
                }
            }
            if (adapter.name.empty())
                return;
            adapter.id = std::to_string(info->ifi_index) + ":" + adapter.name + ":" + address;
            adapter.up = (info->ifi_flags & IFF_UP) && (state == IF_OPER_UP || state == IF_OPER_UNKNOWN);
            adapter.loopback = info->ifi_flags & IFF_LOOPBACK;
            if (counters) {
                timespec boot{};
                std::chrono::nanoseconds uptime{};
                if (clock_gettime(CLOCK_BOOTTIME, &boot) == 0)
                    uptime = std::chrono::seconds(boot.tv_sec) + std::chrono::nanoseconds(boot.tv_nsec);
                adapter.counters = NetworkCounters{adapter.id, counters->rx_bytes, counters->tx_bytes, Clock::now(), uptime};
            }
            if (adapter.up && !adapter.loopback)
                indices.emplace(info->ifi_index, adapter.id);
            snapshot.adapters.push_back(std::move(adapter));
        });

        std::uint32_t bestMetric = std::numeric_limits<std::uint32_t>::max();
        // Route discovery is advisory; counters remain usable if policy restricts the route dump.
        try {
            socket.dump(RTM_GETROUTE, [&](const nlmsghdr* header) {
                if (header->nlmsg_type != RTM_NEWROUTE || header->nlmsg_len < NLMSG_LENGTH(sizeof(rtmsg)))
                    return;
                const auto* route = static_cast<const rtmsg*>(NLMSG_DATA(header));
                if ((route->rtm_family != AF_INET && route->rtm_family != AF_INET6) ||
                    route->rtm_dst_len != 0 || route->rtm_type != RTN_UNICAST)
                    return;
                int index = 0;
                std::uint32_t metric = 0;
                std::uint32_t table = route->rtm_table;
                int length = RTM_PAYLOAD(header);
                for (auto* attr = RTM_RTA(route); RTA_OK(attr, length); attr = RTA_NEXT(attr, length)) {
                    if (attr->rta_type == RTA_OIF) readAttribute(attr, index);
                    if (attr->rta_type == RTA_PRIORITY) readAttribute(attr, metric);
                    if (attr->rta_type == RTA_TABLE) readAttribute(attr, table);
                }
                const auto found = indices.find(index);
                if (table == RT_TABLE_MAIN && found != indices.end() &&
                    (metric < bestMetric || (metric == bestMetric && (!snapshot.primary || found->second < *snapshot.primary)))) {
                    bestMetric = metric;
                    snapshot.primary = found->second;
                }
            });
        } catch (const std::exception&) {
            snapshot.primary.reset();
        }
        std::sort(snapshot.adapters.begin(), snapshot.adapters.end(), [](const auto& a, const auto& b) {
            return a.name == b.name ? a.id < b.id : a.name < b.name;
        });
    } catch (const std::exception& error) {
        snapshot.adapters.clear();
        snapshot.primary.reset();
        snapshot.error = error.what();
    }
    return snapshot;
}
std::unique_ptr<INetworkProvider> makeNetworkProvider() {
    return std::make_unique<LinuxNetworkProvider>();
}
} // namespace netmeter
