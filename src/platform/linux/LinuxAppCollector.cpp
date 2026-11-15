#include "platform/AppCollectorBackend.h"
#include "AppBpfTypes.h"
#include <bpf/libbpf.h>
#include <bpf/bpf.h>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <map>
#include <vector>
#include <array>

// The object is linked as a resource into the collector library.
static void initializeBpfResource() { Q_INIT_RESOURCE(appbpf); }
namespace netmeter {
namespace {
quint64 processBirth(quint32 pid) {
    QFile file(QString("/proc/%1/stat").arg(pid)); if (!file.open(QIODevice::ReadOnly)) return 0;
    const auto data = file.readAll(); const auto end = data.lastIndexOf(')');
    const auto fields = data.mid(end + 2).split(' '); // First field is #3; starttime is #22.
    return end >= 0 && fields.size() > 19 ? fields[19].toULongLong() : 0;
}
using Key = std::array<unsigned char,sizeof(nm_key)>;
Key bytes(const nm_key& key) { Key value{}; std::memcpy(value.data(), &key, sizeof(key)); return value; }
class LinuxAppCollector final : public AppCollectorBackend {
    bpf_object* object_ = nullptr;
    std::vector<bpf_link*> links_;
    int configFd_ = -1, countsFd_ = -1, lossesFd_ = -1;
    nm_config config_{}; uid_t user_ = 0;
    std::map<Key,nm_counts> previous_;
    QString error_; bool permission_ = false; quint64 lastLoss_ = 0;
    bool fail(const QString& message) {
        const auto code = errno; permission_ = code == EPERM || code == EACCES;
        error_ = message + ": " + QString::fromLocal8Bit(std::strerror(code)); return false;
    }
public:
    ~LinuxAppCollector() override { stop(); }
    bool start(quint32 index, qint64 userProcess) override {
        stop(); error_.clear(); permission_ = false;
        struct stat info{};
        if (::stat(qPrintable(QString("/proc/%1").arg(userProcess)), &info) != 0) return fail("Cannot verify requesting user");
        user_ = info.st_uid;
        if (!QFile::exists("/sys/fs/cgroup/cgroup.controllers") || !QFile::exists("/sys/kernel/btf/vmlinux")) {
            error_ = "Per-app accounting requires cgroup v2 and kernel BTF (Linux 5.15 or later recommended)."; return false;
        }
        initializeBpfResource(); QFile file(":/collector/netmeter-apps.bpf.o");
        if (!file.open(QIODevice::ReadOnly)) { error_ = "Embedded accounting program is unavailable."; return false; }
        const auto data = file.readAll();
        object_ = bpf_object__open_mem(data.constData(), size_t(data.size()), nullptr);
        if (libbpf_get_error(object_)) { object_ = nullptr; return fail("Cannot open accounting program"); }
        if (bpf_object__load(object_) != 0) { fail("Cannot load accounting program (BPF permissions required)"); stop(); return false; }
        configFd_ = bpf_object__find_map_fd_by_name(object_, "config");
        countsFd_ = bpf_object__find_map_fd_by_name(object_, "counts");
        lossesFd_ = bpf_object__find_map_fd_by_name(object_, "losses");
        const auto cgroup = ::open("/sys/fs/cgroup", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (cgroup < 0) { fail("Cannot open cgroup v2 root"); stop(); return false; }
        bpf_program* program;
        bpf_object__for_each_program(program, object_) {
            auto* link = bpf_program__attach_cgroup(program, cgroup);
            if (libbpf_get_error(link)) {
                fail("Cannot attach accounting program"); ::close(cgroup); stop(); return false;
            }
            links_.push_back(link);
        }
        ::close(cgroup); config_.generation = 0; lastLoss_ = 0;
        return selectInterface(index);
    }
    bool selectInterface(quint32 index) override {
        config_.ifindex = index; ++config_.generation; const quint32 zero = 0;
        if (bpf_map_update_elem(configFd_, &zero, &config_, BPF_ANY) != 0) return fail("Cannot select accounting interface");
        previous_.clear(); return true;
    }
    AppCaptureData take() override {
        AppCaptureData result;
        quint32 zero = 0; quint64 lost = 0;
        if (bpf_map_lookup_elem(lossesFd_, &zero, &lost) == 0) { if (lost >= lastLoss_) result.lost = lost - lastLoss_; lastLoss_ = lost; }
        nm_key key{}, next{}; bool first = true; std::vector<nm_key> remove;
        // Bounded even if the kernel updates the map concurrently.
        for (int seen = 0; seen < 8192 && bpf_map_get_next_key(countsFd_, first ? nullptr : &key, &next) == 0; ++seen) {
            key = next; first = false; nm_counts counts{};
            if (bpf_map_lookup_elem(countsFd_, &key, &counts) != 0) continue;
            if (key.generation != config_.generation || key.ifindex != config_.ifindex) { remove.push_back(key); continue; }
            auto& before = previous_[bytes(key)];
            quint64 rx = counts.rx, tx = counts.tx;
            if (before.incarnation == counts.incarnation) {
                if (rx < before.rx || tx < before.tx) { ++result.lost; before = counts; continue; }
                rx -= before.rx; tx -= before.tx;
            } else if (before.incarnation) ++result.lost;
            before = counts;
            if (!rx && !tx) {
                if (key.pid && !processBirth(key.pid)) { remove.push_back(key); previous_.erase(bytes(key)); }
                continue;
            }
            QString id = "_unattributed", name = "Unattributed / pre-existing socket", path;
            const auto ticks = sysconf(_SC_CLK_TCK);
            const auto birth = key.pid ? processBirth(key.pid) : 0;
            if (birth && ticks > 0 && (key.born / 1000000000ULL * quint64(ticks) + (key.born % 1000000000ULL) * quint64(ticks) / 1000000000ULL) == birth) {
                if (key.uid != user_) { id = "_system"; name = "System / other users"; }
                else {
                    path = QFileInfo(QString("/proc/%1/exe").arg(key.pid)).symLinkTarget();
                    if (!path.isEmpty() && processBirth(key.pid) == birth) { id = applicationIdentity(path); name = QFileInfo(path).fileName(); }
                    else path.clear();
                }
            }
            result.entries.push_back({id,name,path,rx,tx});
            if (key.pid && !processBirth(key.pid)) { remove.push_back(key); previous_.erase(bytes(key)); }
        }
        for (const auto& old : remove) bpf_map_delete_elem(countsFd_, &old);
        return result;
    }
    void stop() override {
        for (auto* link : links_) bpf_link__destroy(link);
        links_.clear();
        if (object_) bpf_object__close(object_);
        object_ = nullptr;
        configFd_ = countsFd_ = lossesFd_ = -1; previous_.clear();
    }
    QString error() const override { return error_; }
    bool permissionRequired() const override { return permission_; }
};
}
std::unique_ptr<AppCollectorBackend> makeAppCollectorBackend() { return std::make_unique<LinuxAppCollector>(); }
}
