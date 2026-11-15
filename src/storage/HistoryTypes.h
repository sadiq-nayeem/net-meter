#pragma once
#include <QDate>
#include <QMetaType>
#include <QString>
#include <QTimeZone>
#include <cstdint>
#include <vector>

namespace netmeter {
struct HistoryInterval {
    qint64 endUtcMs = 0;
    qint64 measuredMs = 0;
    QString interfaceId;
    QString interfaceName;
    std::uint64_t downloaded = 0;
    std::uint64_t uploaded = 0;
    bool clockAdjusted = false;
};
struct HistoryBucket {
    qint64 utcMinute = 0;
    qint64 measuredMs = 0;
    std::uint64_t downloaded = 0;
    std::uint64_t uploaded = 0;
};
std::vector<HistoryBucket> splitHistoryInterval(const HistoryInterval& interval);
struct HistoryQuery {
    quint64 requestId = 0;
    QDate from;
    QDate through;
    QTimeZone zone = QTimeZone::systemTimeZone();
    bool monthly = false;
    QString interfaceId; // Empty explicitly means selected interfaces over time.
    int channel = 0; // Independent UI consumers may each coalesce their latest request.
    QString idPrefix;
    bool includeEntities = false;
    bool weekly = false; // ISO weeks start on Monday; range edges remain clipped.
};
struct HistoryRow {
    QDate period;
    std::uint64_t downloaded = 0;
    std::uint64_t uploaded = 0;
    qint64 measuredMs = 0;
    bool clockAdjusted = false;
    bool saturated = false;
};
struct HistoryInterface { QString id; QString name; };
struct HistoryEntity { QString id, name; std::uint64_t downloaded = 0, uploaded = 0; bool saturated = false; };
struct HistoryResult {
    HistoryQuery query;
    std::vector<HistoryRow> rows;
    std::vector<HistoryInterface> interfaces;
    QString error;
    qint64 firstSavedUtcMs = 0;
    qint64 lastSavedUtcMs = 0;
    bool pruned = false;
    bool collectionLoss = false;
    std::vector<HistoryEntity> entities;
    bool entitiesLimited = false;
};
struct HistoryStatus {
    bool ready = false;
    bool enabled = true;
    bool clearing = false;
    int retentionDays = 365;
    int pending = 0;
    quint64 dropped = 0;
    qint64 lastSavedUtcMs = 0;
    QString error;
};
} // namespace netmeter
Q_DECLARE_METATYPE(netmeter::HistoryResult)
Q_DECLARE_METATYPE(netmeter::HistoryStatus)
Q_DECLARE_METATYPE(netmeter::HistoryQuery)
