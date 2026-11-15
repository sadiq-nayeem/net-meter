#include "platform/AppCollectorBackend.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <tdh.h>
#include <iphlpapi.h>
#include <QFileInfo>
#include <QUuid>
#include <QRegularExpression>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
#include <array>
#include <cstring>
#include <algorithm>

namespace netmeter {
namespace {
constexpr GUID tcpGuid{0x9a280ac0,0xc8e0,0x11d1,{0x84,0xe2,0x00,0xc0,0x4f,0xb9,0x98,0xa2}};
constexpr GUID udpGuid{0xbf3a50c5,0xa9c9,0x4988,{0xa0,0x05,0x2d,0xf0,0xb7,0xc8,0x0f,0x80}};
quint64 fileTime(FILETIME value) { return (quint64(value.dwHighDateTime) << 32) | value.dwLowDateTime; }
QByteArray sidFor(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    HANDLE token = nullptr; QByteArray sid;
    if (process && OpenProcessToken(process, TOKEN_QUERY, &token)) {
        DWORD needed = 0; GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
        std::vector<char> storage(needed);
        if (needed && GetTokenInformation(token, TokenUser, storage.data(), needed, &needed)) {
            auto* user = reinterpret_cast<TOKEN_USER*>(storage.data());
            sid = QByteArray(static_cast<const char*>(user->User.Sid), GetLengthSid(user->User.Sid));
        }
        CloseHandle(token);
    }
    if (process) CloseHandle(process);
    return sid;
}
void removeAbandonedSessions() {
    constexpr ULONG capacity=128;
    std::vector<std::vector<char>> storage(capacity,std::vector<char>(sizeof(EVENT_TRACE_PROPERTIES)+2048*sizeof(wchar_t)));
    std::array<EVENT_TRACE_PROPERTIES*,capacity> sessions{};
    for(ULONG n=0;n<capacity;++n){sessions[n]=reinterpret_cast<EVENT_TRACE_PROPERTIES*>(storage[n].data());sessions[n]->Wnode.BufferSize=ULONG(storage[n].size());sessions[n]->LoggerNameOffset=sizeof(EVENT_TRACE_PROPERTIES);}
    ULONG count=0;const auto result=QueryAllTracesW(sessions.data(),capacity,&count);if(result!=ERROR_SUCCESS && result!=ERROR_MORE_DATA)return;
    const QRegularExpression pattern("^NetMeterApps-(\\d+)-(\\d+)-[0-9a-f-]{36}$");
    for(ULONG n=0;n<std::min(count,capacity);++n){auto* entry=sessions[n];
        const auto* name=reinterpret_cast<const wchar_t*>(storage[n].data()+entry->LoggerNameOffset);
        const auto match=pattern.match(QString::fromWCharArray(name));if(!match.hasMatch())continue;
        const auto pid=match.captured(1).toULong();const auto birth=match.captured(2).toULongLong();
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,DWORD(pid));bool abandoned=false;
        if(process){FILETIME created{},exited{},kernel{},user{};DWORD status=STILL_ACTIVE;
            if(GetProcessTimes(process,&created,&exited,&kernel,&user)&&GetExitCodeProcess(process,&status))abandoned=fileTime(created)!=birth || status!=STILL_ACTIVE;
            CloseHandle(process);}
        else abandoned=GetLastError()==ERROR_INVALID_PARAMETER;
        if(abandoned)ControlTraceW(0,name,entry,EVENT_TRACE_CONTROL_STOP);
    }
}
class WindowsAppCollector final : public AppCollectorBackend {
    struct Raw { quint64 rx = 0, tx = 0, first = 0; };
    std::mutex mutex_;
    std::map<DWORD, Raw> pending_;
    std::vector<QByteArray> addresses_;
    std::vector<char> properties_;
    QByteArray userSid_;
    std::wstring name_;
    TRACEHANDLE session_ = 0, consumer_ = INVALID_PROCESSTRACE_HANDLE;
    std::thread consumerThread_;
    QString error_; bool permission_ = false;
    quint32 index_ = 0; quint64 lastLost_ = 0, localLost_ = 0;
    quint64 cutoff_ = 0;
    EVENT_TRACE_PROPERTIES* properties() { return reinterpret_cast<EVENT_TRACE_PROPERTIES*>(properties_.data()); }
    void fail(ULONG code, const QString& where) {
        permission_ = code == ERROR_ACCESS_DENIED || code == ERROR_PRIVILEGE_NOT_HELD;
        error_ = QString("%1 failed (Windows error %2).%3").arg(where).arg(code)
            .arg(permission_ ? " Administrator permission is required for ETW network accounting." : "");
    }
    static QByteArray property(EVENT_RECORD* event, const wchar_t* name) {
        PROPERTY_DATA_DESCRIPTOR desc{}; desc.PropertyName = reinterpret_cast<ULONGLONG>(name); desc.ArrayIndex = ULONG_MAX;
        ULONG size = 0;
        if (TdhGetPropertySize(event, 0, nullptr, 1, &desc, &size) != ERROR_SUCCESS || !size || size > 64) return {};
        QByteArray value(int(size), '\0');
        if (TdhGetProperty(event, 0, nullptr, 1, &desc, size, reinterpret_cast<PBYTE>(value.data())) != ERROR_SUCCESS) return {};
        return value;
    }
    static void WINAPI callback(EVENT_RECORD* event) {
        auto* self = static_cast<WindowsAppCollector*>(event->UserContext);
        const auto& guid = event->EventHeader.ProviderId;
        if (!IsEqualGUID(guid, tcpGuid) && !IsEqualGUID(guid, udpGuid)) return;
        const auto opcode = event->EventHeader.EventDescriptor.Opcode;
        const bool receive = opcode == 11 || opcode == 27;
        if (!receive && opcode != 10 && opcode != 26) return;
        const auto pidBytes = property(event, L"PID"), sizeBytes = property(event, L"size");
        auto address = property(event, receive ? L"daddr" : L"saddr");
        std::lock_guard lock(self->mutex_);
        if (quint64(event->EventHeader.TimeStamp.QuadPart) < self->cutoff_) return;
        if (pidBytes.size() != 4 || sizeBytes.size() != 4 || (address.size() != 4 && address.size() != 16)) {
            ++self->localLost_; return;
        }
        if (std::find(self->addresses_.begin(), self->addresses_.end(), address) == self->addresses_.end()) return;
        DWORD pid = 0, size = 0;
        std::memcpy(&pid, pidBytes.data(), 4); std::memcpy(&size, sizeBytes.data(), 4);
        if (!self->pending_.contains(pid) && self->pending_.size() >= 2047) { pid = 0; ++self->localLost_; }
        auto& value = self->pending_[pid];
        if (receive) value.rx += size; else value.tx += size;
        const auto timestamp = quint64(event->EventHeader.TimeStamp.QuadPart);
        if (!value.first || timestamp < value.first) value.first = timestamp;
    }
    void refreshAddresses() {
        ULONG size = 16384; std::vector<char> buffer(size);
        auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        ULONG result = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, adapters, &size);
        if (result == ERROR_BUFFER_OVERFLOW) {
            buffer.resize(size); adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
            result = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, adapters, &size);
        }
        std::vector<QByteArray> addresses;
        std::map<QByteArray,ULONG> owners;
        if (result == NO_ERROR) for (auto* a = adapters; a; a = a->Next) {
            for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
                const auto* sa = u->Address.lpSockaddr;
                QByteArray address;ULONG owner=0;
                if (sa->sa_family == AF_INET) { address=QByteArray(reinterpret_cast<const char*>(&reinterpret_cast<const sockaddr_in*>(sa)->sin_addr),4);owner=a->IfIndex; }
                if (sa->sa_family == AF_INET6) { address=QByteArray(reinterpret_cast<const char*>(&reinterpret_cast<const sockaddr_in6*>(sa)->sin6_addr),16);owner=a->Ipv6IfIndex; }
                if(address.isEmpty())continue;
                auto [it,inserted]=owners.emplace(address,owner);
                if(!inserted && it->second!=owner)it->second=0; // Ambiguous local addresses cannot identify an interface.
            }
        }
        for(const auto& [address,owner]:owners)if(owner==index_ && index_)addresses.push_back(address);
        std::lock_guard lock(mutex_); addresses_ = std::move(addresses);
        if (result != NO_ERROR) ++localLost_;
    }
public:
    ~WindowsAppCollector() override { stop(); }
    bool start(quint32 index, qint64 userProcess) override {
        stop(); error_.clear(); permission_ = false; userSid_ = sidFor(DWORD(userProcess));
        if (userSid_.isEmpty()) { error_ = "Could not verify the requesting user's identity."; return false; }
        HANDLE token = nullptr;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
            TOKEN_PRIVILEGES privileges{}; privileges.PrivilegeCount = 1;
            if (LookupPrivilegeValueW(nullptr, SE_SYSTEM_PROFILE_NAME, &privileges.Privileges[0].Luid)) {
                privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; AdjustTokenPrivileges(token, FALSE, &privileges, 0, nullptr, nullptr);
            }
            CloseHandle(token);
        }
        removeAbandonedSessions();
        FILETIME created{},exited{},kernel{},user{};GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user);
        name_ = QString("NetMeterApps-%1-%2-%3").arg(GetCurrentProcessId()).arg(fileTime(created)).arg(QUuid::createUuid().toString(QUuid::WithoutBraces)).toStdWString();
        properties_.assign(sizeof(EVENT_TRACE_PROPERTIES) + (name_.size() + 1) * sizeof(wchar_t), 0);
        auto* p = properties(); p->Wnode.BufferSize = ULONG(properties_.size());
        p->Wnode.Flags = WNODE_FLAG_TRACED_GUID; p->Wnode.ClientContext = 1;
        const auto sessionGuid = QUuid::createUuid().toRfc4122();
        std::memcpy(&p->Wnode.Guid,sessionGuid.constData(),sizeof(GUID)); // Private system logger; never the reserved NT Kernel Logger GUID.
        p->LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_SYSTEM_LOGGER_MODE;
        p->EnableFlags = EVENT_TRACE_FLAG_NETWORK_TCPIP; p->BufferSize = 64; p->MinimumBuffers = 8; p->MaximumBuffers = 32; p->FlushTimer = 1;
        p->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
        std::memcpy(properties_.data() + p->LoggerNameOffset, name_.c_str(), (name_.size() + 1) * sizeof(wchar_t));
        const auto result = StartTraceW(&session_, name_.c_str(), p);
        if (result != ERROR_SUCCESS) { session_ = 0; fail(result, "Starting ETW"); return false; }
        EVENT_TRACE_LOGFILEW log{}; log.LoggerName = name_.data(); log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
        log.EventRecordCallback = &callback; log.Context = this;
        consumer_ = OpenTraceW(&log);
        if (consumer_ == INVALID_PROCESSTRACE_HANDLE) { fail(GetLastError(), "Opening ETW"); stop(); return false; }
        index_ = index; refreshAddresses(); lastLost_ = 0;
        FILETIME now{}; GetSystemTimeAsFileTime(&now); cutoff_ = fileTime(now);
        consumerThread_ = std::thread([this] { ProcessTrace(&consumer_, 1, nullptr, nullptr); });
        return true;
    }
    bool selectInterface(quint32 index) override {
        index_ = index; refreshAddresses(); std::lock_guard lock(mutex_);
        FILETIME now{}; GetSystemTimeAsFileTime(&now); cutoff_ = fileTime(now); pending_.clear(); return true;
    }
    AppCaptureData take() override {
        refreshAddresses(); AppCaptureData result; std::map<DWORD,Raw> raw;
        { std::lock_guard lock(mutex_); raw.swap(pending_); result.lost = localLost_; localLost_ = 0; }
        if (session_ && ControlTraceW(session_, name_.c_str(), properties(), EVENT_TRACE_CONTROL_QUERY) == ERROR_SUCCESS) {
            const auto lost = quint64(properties()->EventsLost) + properties()->RealTimeBuffersLost;
            if (lost >= lastLost_) result.lost += lost - lastLost_; lastLost_ = lost;
        }
        for (const auto& [pid, counts] : raw) {
            QString path, id = "_unattributed", name = "Unattributed / protected process";
            HANDLE process = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
            FILETIME birth{}, exit{}, kernel{}, user{};
            if (process && GetProcessTimes(process, &birth, &exit, &kernel, &user) && fileTime(birth) <= counts.first) {
                const auto sid = sidFor(pid);
                if (!sid.isEmpty() && sid != userSid_) { id = "_system"; name = "System / other users"; }
                else if (sid == userSid_) {
                    wchar_t value[32768]; DWORD size = 32768;
                    if (QueryFullProcessImageNameW(process, 0, value, &size)) {
                        path = QString::fromWCharArray(value, int(size)); id = applicationIdentity(path); name = QFileInfo(path).fileName();
                    }
                }
            }
            if (process) CloseHandle(process);
            result.entries.push_back({id,name,path,counts.rx,counts.tx});
        }
        return result;
    }
    void stop() override {
        if (session_) { ControlTraceW(session_, name_.c_str(), properties(), EVENT_TRACE_CONTROL_STOP); session_ = 0; }
        if (consumer_ != INVALID_PROCESSTRACE_HANDLE) { CloseTrace(consumer_); }
        if (consumerThread_.joinable()) consumerThread_.join();
        consumer_ = INVALID_PROCESSTRACE_HANDLE;
        std::lock_guard lock(mutex_); pending_.clear(); addresses_.clear();
    }
    QString error() const override { return error_; }
    bool permissionRequired() const override { return permission_; }
};
}
std::unique_ptr<AppCollectorBackend> makeAppCollectorBackend() { return std::make_unique<WindowsAppCollector>(); }
}
