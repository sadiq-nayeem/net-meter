#include "HistoryService.h"
#include "HistoryStore.h"
#include <QMutex>
#include <QMutexLocker>
#include <QTimer>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>

namespace netmeter {
struct HistoryMailbox {
    QMutex mutex;
    std::deque<HistoryInterval> queue;
    std::map<int,HistoryQuery> queries;
    bool collectionLoss = false;
    HistoryStatus status;
    TimePoint enabledSince = Clock::now();
    bool wakeQueued = false;
    bool clearRequested = false;
};
class HistoryWorker : public QObject {
    Q_OBJECT
public:
    HistoryWorker(QString path, std::shared_ptr<HistoryMailbox> mailbox) : path_(std::move(path)), mailbox_(std::move(mailbox)) {}
    void initialize() {
        timer_ = new QTimer(this);
        timer_->setInterval(5000);
        connect(timer_, &QTimer::timeout, this, &HistoryWorker::process);
        timer_->start(); process();
    }
    void process() {
        std::map<int,HistoryQuery> queries;
        bool clear = false;
        int retention = 365;
        {
            QMutexLocker lock(&mailbox_->mutex);
            mailbox_->wakeQueued = false; clear = mailbox_->clearRequested;
            queries.swap(mailbox_->queries); retention = mailbox_->status.retentionDays;
        }
        if (!ready_) ready_ = store_.open(path_);
        QString error = ready_ ? QString() : store_.error();
        if (ready_ && clear) {
            // A clear request pauses intake until the worker has completed it.
            pending_.clear(); token_.clear();
            if (store_.clear()) {
                lossMarked_ = false;
                QMutexLocker lock(&mailbox_->mutex);
                mailbox_->queue.clear(); mailbox_->status.dropped = 0; mailbox_->collectionLoss = false;
                mailbox_->clearRequested = false; mailbox_->enabledSince = Clock::now();
            } else error = store_.error();
        }
        if (ready_ && !clear) {
            if (pending_.empty()) {
                QMutexLocker lock(&mailbox_->mutex);
                pending_.assign(mailbox_->queue.begin(), mailbox_->queue.end());
                if (!pending_.empty()) token_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
            }
            if (!pending_.empty()) {
                if (store_.append(pending_, token_, retention, QDateTime::currentMSecsSinceEpoch())) {
                    QMutexLocker lock(&mailbox_->mutex);
                    mailbox_->queue.erase(mailbox_->queue.begin(), mailbox_->queue.begin() + static_cast<std::ptrdiff_t>(pending_.size()));
                    pending_.clear(); token_.clear(); lastRetention_ = retention;
                } else error = store_.error();
            } else if (retention != lastRetention_) {
                if (store_.append({}, QUuid::createUuid().toString(QUuid::WithoutBraces), retention, QDateTime::currentMSecsSinceEpoch()))
                    lastRetention_ = retention;
                else error = store_.error();
            }
        }
        bool lost = false;
        { QMutexLocker lock(&mailbox_->mutex); lost = mailbox_->status.dropped > 0 || mailbox_->collectionLoss; }
        if (ready_ && lost && !lossMarked_ && error.isEmpty()) {
            lossMarked_ = store_.noteCollectionLoss();
            if (!lossMarked_) error = store_.error();
        }
        for (const auto& [channel,query] : queries) {
            auto result = ready_ ? store_.query(query) : HistoryResult();
            result.query = query;
            if (!error.isEmpty()) result.error = error;
            emit resultReady(result);
        }
        HistoryStatus status;
        const auto lastSaved = ready_ ? store_.lastSavedUtcMs() : 0;
        if (error.isEmpty() && !store_.error().isEmpty()) error = store_.error();
        {
            QMutexLocker lock(&mailbox_->mutex);
            mailbox_->status.ready = ready_;
            mailbox_->status.error = error;
            mailbox_->status.clearing = mailbox_->clearRequested;
            mailbox_->status.pending = static_cast<int>(mailbox_->queue.size());
            mailbox_->status.lastSavedUtcMs = lastSaved;
            status = mailbox_->status;
        }
        emit statusChanged(status);
    }
    void shutdown() {
        timer_->stop();
        process();
        // A successful retry may have committed a previous pending batch while
        // newer records waited behind it. Drain those too on normal shutdown.
        bool remaining = false, failed = false;
        {
            QMutexLocker lock(&mailbox_->mutex);
            remaining = !mailbox_->queue.empty(); failed = !mailbox_->status.error.isEmpty();
        }
        if (remaining && !failed) process();
        store_.close();
    }
signals:
    void resultReady(const netmeter::HistoryResult& result);
    void statusChanged(const netmeter::HistoryStatus& status);
private:
    QString path_;
    std::shared_ptr<HistoryMailbox> mailbox_;
    HistoryStore store_;
    QTimer* timer_ = nullptr;
    bool ready_ = false;
    bool lossMarked_ = false;
    int lastRetention_ = 0;
    std::vector<HistoryInterval> pending_;
    QString token_;
};
HistoryService::HistoryService(QString path, bool enabled, int retention, QObject* parent)
    : QObject(parent), mailbox_(std::make_shared<HistoryMailbox>()) {
    qRegisterMetaType<HistoryResult>(); qRegisterMetaType<HistoryStatus>();
    mailbox_->status.enabled = enabled; mailbox_->status.retentionDays = std::clamp(retention, 30, 1095);
    thread_.setObjectName("history-storage");
    worker_ = new HistoryWorker(std::move(path), mailbox_); worker_->moveToThread(&thread_);
    connect(&thread_, &QThread::started, worker_, &HistoryWorker::initialize);
    connect(&thread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(worker_, &HistoryWorker::resultReady, this, &HistoryService::resultReady);
    connect(worker_, &HistoryWorker::statusChanged, this, &HistoryService::statusChanged);
    thread_.start();
}
HistoryService::~HistoryService() { stop(); }
void HistoryService::wake() {
    bool send = false;
    {
        QMutexLocker lock(&mailbox_->mutex);
        if (!mailbox_->wakeQueued) { mailbox_->wakeQueued = true; send = true; }
    }
    if (send) QMetaObject::invokeMethod(worker_, &HistoryWorker::process, Qt::QueuedConnection);
}
void HistoryService::record(const MonitorUpdate& update, QDateTime utc, TimePoint steady) {
    if (stopped_) return;
    const auto& sample = update.sample;
    if (!utc.isValid() || (previousSample_ && sample.timestamp <= *previousSample_)) return;
    const auto lag = std::chrono::duration_cast<std::chrono::milliseconds>(steady - sample.timestamp).count();
    const qint64 end = update.observedUtc
        ? std::chrono::duration_cast<std::chrono::milliseconds>(update.observedUtc->time_since_epoch()).count()
        : utc.toMSecsSinceEpoch() - lag;
    bool adjusted = false;
    if (previousSample_) {
        const auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(sample.timestamp - *previousSample_).count();
        adjusted = std::abs(static_cast<double>(end - previousUtc_ - delta)) > 2000;
    }
    previousSample_ = sample.timestamp; previousUtc_ = end;
    if (!sample.valid() || !std::isfinite(sample.measuredSeconds) || sample.measuredSeconds <= 0 || sample.measuredSeconds > 60) return;
    const auto measured = std::max<qint64>(1, static_cast<qint64>(std::llround(sample.measuredSeconds * 1000)));
    const auto actualDuration = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(sample.measuredSeconds));
    if (update.sample.adapterId.empty()) return;
    HistoryStatus overflow;
    bool dropped = false;
    {
        QMutexLocker lock(&mailbox_->mutex);
        if (!mailbox_->status.enabled || mailbox_->clearRequested
            || sample.timestamp - actualDuration < mailbox_->enabledSince) return;
        if (mailbox_->queue.size() >= maximumPending) {
            ++mailbox_->status.dropped; overflow = mailbox_->status; dropped = true;
        } else {
            mailbox_->queue.push_back({end, measured, QString::fromStdString(sample.adapterId), QString::fromStdString(update.adapterName),
                                       sample.rxDelta, sample.txDelta, adjusted});
        }
    }
    if (dropped) emit statusChanged(overflow);
}
void HistoryService::configure(bool enabled, int retention) {
    if (stopped_) return;
    {
        QMutexLocker lock(&mailbox_->mutex);
        if (enabled && !mailbox_->status.enabled) mailbox_->enabledSince = Clock::now();
        mailbox_->status.enabled = enabled; mailbox_->status.retentionDays = std::clamp(retention, 30, 1095);
    }
    wake();
}
void HistoryService::request(HistoryQuery query) {
    if (stopped_) return;
    if (query.channel < 0 || query.channel >= 8) return;
    { QMutexLocker lock(&mailbox_->mutex); mailbox_->queries[query.channel] = std::move(query); }
    wake();
}
void HistoryService::recordAccepted(HistoryInterval interval, TimePoint began) {
    if (stopped_ || interval.interfaceId.isEmpty() || interval.measuredMs <= 0 || interval.measuredMs > 60000) return;
    QMutexLocker lock(&mailbox_->mutex);
    if (!mailbox_->status.enabled || mailbox_->clearRequested || began < mailbox_->enabledSince) return;
    if (mailbox_->queue.size() >= maximumPending) ++mailbox_->status.dropped;
    else mailbox_->queue.push_back(std::move(interval));
}
void HistoryService::noteCollectionLoss() {
    if (stopped_) return;
    { QMutexLocker lock(&mailbox_->mutex); mailbox_->collectionLoss = true; }
    wake();
}
void HistoryService::clear() {
    if (stopped_) return;
    { QMutexLocker lock(&mailbox_->mutex); mailbox_->clearRequested = true; }
    wake();
}
HistoryStatus HistoryService::stop() {
    if (!stopped_) {
        stopped_ = true;
        QMetaObject::invokeMethod(worker_, &HistoryWorker::shutdown, Qt::BlockingQueuedConnection);
        thread_.quit(); thread_.wait();
    }
    QMutexLocker lock(&mailbox_->mutex);
    return mailbox_->status;
}
} // namespace netmeter
#include "HistoryService.moc"
