#pragma once
#include "HistoryTypes.h"
#include <QSqlDatabase>

namespace netmeter {
// Created, used and destroyed on the history worker thread only.
class HistoryStore {
public:
    explicit HistoryStore(int maximumBuckets = 1000000) : maximumBuckets_(qBound(1, maximumBuckets, 1000000)) {}
    ~HistoryStore();
    HistoryStore(const HistoryStore&) = delete;
    HistoryStore& operator=(const HistoryStore&) = delete;
    bool open(const QString& path);
    void close();
    bool append(const std::vector<HistoryInterval>& intervals, const QString& batchToken,
                int retentionDays, qint64 nowUtcMs);
    HistoryResult query(const HistoryQuery& request);
    bool clear();
    bool noteCollectionLoss();
    QString error() const { return error_; }
    bool isOpen() const { return initialized_ && database_.isOpen(); }
    qint64 lastSavedUtcMs();
private:
    bool execute(const QString& sql);
    QString metadata(const QString& key);
    bool setMetadata(const QString& key, const QString& value);
    bool fail(const QString& message);
    QSqlDatabase database_;
    QString connectionName_;
    QString error_;
    bool initialized_ = false;
    int maximumBuckets_;
};
} // namespace netmeter
