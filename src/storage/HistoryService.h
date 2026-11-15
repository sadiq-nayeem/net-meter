#pragma once
#include "core/NetworkTypes.h"
#include "HistoryTypes.h"
#include <QDateTime>
#include <QObject>
#include <QThread>
#include <memory>
#include <optional>

namespace netmeter {
struct HistoryMailbox;
class HistoryWorker;
class HistoryService : public QObject {
    Q_OBJECT
public:
    static constexpr std::size_t maximumPending = 4096;
    explicit HistoryService(QString path, bool enabled = true, int retentionDays = 365, QObject* parent = nullptr);
    ~HistoryService() override;
    void record(const MonitorUpdate& update, QDateTime observedUtc = QDateTime::currentDateTimeUtc(),
                TimePoint observedSteady = Clock::now());
    void configure(bool enabled, int retentionDays);
    void recordAccepted(HistoryInterval interval, TimePoint began);
    void noteCollectionLoss();
    void request(HistoryQuery query);
    void clear();
    HistoryStatus stop();
signals:
    void resultReady(const netmeter::HistoryResult& result);
    void statusChanged(const netmeter::HistoryStatus& status);
private:
    void wake();
    QThread thread_;
    HistoryWorker* worker_ = nullptr;
    std::shared_ptr<HistoryMailbox> mailbox_;
    std::optional<TimePoint> previousSample_;
    qint64 previousUtc_ = 0;
    bool stopped_ = false;
};
} // namespace netmeter
