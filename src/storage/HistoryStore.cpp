#include "HistoryStore.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <algorithm>
#include <limits>
#include <map>

namespace netmeter {
namespace {
std::uint64_t add(std::uint64_t a, std::uint64_t b, bool& saturated) {
    if (b > std::numeric_limits<std::uint64_t>::max() - a) {
        saturated = true;
        return std::numeric_limits<std::uint64_t>::max();
    }
    return a + b;
}
bool unsignedValue(const QVariant& value, std::uint64_t& result) {
    const auto text = value.toString();
    bool valid = false;
    result = text.toULongLong(&valid);
    return valid && !text.isEmpty() && text.front() != '-';
}
}
HistoryStore::~HistoryStore() { close(); }
bool HistoryStore::fail(const QString& message) { error_ = message; return false; }
bool HistoryStore::execute(const QString& sql) {
    QSqlQuery query(database_);
    return query.exec(sql) || fail(query.lastError().text());
}
void HistoryStore::close() {
    initialized_ = false;
    if (connectionName_.isEmpty()) return;
    database_.close(); database_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName_); connectionName_.clear();
}
bool HistoryStore::open(const QString& path) {
    close(); error_.clear();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return fail("Cannot create the history directory.");
    connectionName_ = "history-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    database_ = QSqlDatabase::addDatabase("QSQLITE", connectionName_);
    database_.setConnectOptions("QSQLITE_BUSY_TIMEOUT=1000");
    database_.setDatabaseName(path);
    if (!database_.open()) return fail(database_.lastError().text());
    int version = -1;
    {
        QSqlQuery query(database_);
        if (!query.exec("PRAGMA user_version") || !query.next()) return fail(query.lastError().text());
        version = query.value(0).toInt();
    }
    if (version != 0 && version != 1) return fail("Unsupported history schema. This database was left unchanged; use a compatible NetMeter build.");
    if (version == 0) {
        QSqlQuery query(database_);
        if (!query.exec("SELECT count(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'") || !query.next())
            return fail(query.lastError().text());
        if (query.value(0).toInt() != 0) return fail("Unrecognized history database; existing tables were left unchanged.");
    }
    if (!execute("PRAGMA journal_mode=WAL") || !execute("PRAGMA wal_autocheckpoint=1000")) return false;
    if (version == 0 && !execute("PRAGMA auto_vacuum=INCREMENTAL")) return false;
    {
        QSqlQuery query(database_);
        if (!query.exec("PRAGMA page_size") || !query.next()) return fail(query.lastError().text());
        const auto limit = (256 * 1024 * 1024) / query.value(0).toInt();
        if (!query.exec(QString("PRAGMA max_page_count=%1").arg(limit)) || !query.next()) return fail(query.lastError().text());
        if (query.value(0).toInt() > limit) return fail("History database exceeds the 256 MiB storage limit.");
    }
    if (version == 0) {
        if (!database_.transaction()) return fail(database_.lastError().text());
        if (!execute("CREATE TABLE traffic (bucket_ms INTEGER NOT NULL, interface_id TEXT NOT NULL, name TEXT NOT NULL, "
                     "rx TEXT NOT NULL, tx TEXT NOT NULL, measured_ms INTEGER NOT NULL, clock_adjusted INTEGER NOT NULL, "
                     "saturated INTEGER NOT NULL, PRIMARY KEY(bucket_ms, interface_id)) WITHOUT ROWID")
            || !execute("CREATE TABLE metadata (key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID")
            || !execute("PRAGMA user_version=1") || !database_.commit()) {
            if (error_.isEmpty()) error_ = database_.lastError().text();
            database_.rollback(); return false;
        }
    }
    initialized_ = execute("SELECT bucket_ms, interface_id, name, rx, tx, measured_ms, clock_adjusted, saturated FROM traffic LIMIT 0")
        && execute("SELECT key, value FROM metadata LIMIT 0");
    return initialized_;
}
QString HistoryStore::metadata(const QString& key) {
    QSqlQuery query(database_); query.prepare("SELECT value FROM metadata WHERE key=?"); query.addBindValue(key);
    if (!query.exec()) { fail(query.lastError().text()); return {}; }
    return query.next() ? query.value(0).toString() : QString();
}
bool HistoryStore::setMetadata(const QString& key, const QString& value) {
    QSqlQuery query(database_); query.prepare("INSERT OR REPLACE INTO metadata(key,value) VALUES(?,?)");
    query.addBindValue(key); query.addBindValue(value);
    return query.exec() || fail(query.lastError().text());
}
qint64 HistoryStore::lastSavedUtcMs() { return isOpen() ? metadata("last_saved").toLongLong() : 0; }
bool HistoryStore::append(const std::vector<HistoryInterval>& intervals, const QString& token, int retentionDays, qint64 now) {
    if (!isOpen()) return fail("History storage is not open with a supported schema.");
    error_.clear();
    if (token.isEmpty()) return fail("A history batch needs an identity.");
    if (metadata("last_batch") == token) return true;
    if (!error_.isEmpty()) return false;
    if (!database_.transaction()) return fail(database_.lastError().text());
    const auto rollback = [&](const QString& message) { database_.rollback(); return fail(message); };
    qint64 last = lastSavedUtcMs();
    if (!error_.isEmpty()) return rollback(error_);
    const auto cutoff = QDateTime::fromMSecsSinceEpoch(now, QTimeZone::utc()).addDays(-std::clamp(retentionDays, 30, 1095)).toMSecsSinceEpoch();
    const auto minuteCutoff = cutoff - (cutoff % 60000 + 60000) % 60000;
    QSqlQuery preprune(database_); preprune.prepare("DELETE FROM traffic WHERE bucket_ms<?"); preprune.addBindValue(minuteCutoff);
    if (!preprune.exec()) return rollback(preprune.lastError().text());
    const bool previouslyPruned = preprune.numRowsAffected() > 0;
    for (const auto& interval : intervals) {
        if (interval.interfaceId.isEmpty() || interval.interfaceId.size() > 1024 || interval.interfaceName.size() > 1024)
            return rollback("Invalid history interface identity.");
        std::vector<HistoryBucket> buckets;
        try { buckets = splitHistoryInterval(interval); }
        catch (const std::exception& error) { return rollback(QString::fromUtf8(error.what())); }
        for (const auto& bucket : buckets) {
            std::uint64_t rx = 0, tx = 0;
            qint64 measured = 0; bool adjusted = interval.clockAdjusted, saturated = false;
            {
                QSqlQuery read(database_); read.prepare("SELECT rx,tx,measured_ms,clock_adjusted,saturated FROM traffic WHERE bucket_ms=? AND interface_id=?");
                read.addBindValue(bucket.utcMinute); read.addBindValue(interval.interfaceId);
                if (!read.exec()) return rollback(read.lastError().text());
                if (read.next()) {
                    if (!unsignedValue(read.value(0), rx) || !unsignedValue(read.value(1), tx)) return rollback("Corrupt history byte count.");
                    bool durationValid = false;
                    measured = read.value(2).toLongLong(&durationValid); adjusted = adjusted || read.value(3).toBool(); saturated = read.value(4).toBool();
                    if (!durationValid || measured < 0 || measured > std::numeric_limits<qint64>::max() - bucket.measuredMs) return rollback("Invalid history duration.");
                }
            }
            rx = add(rx, bucket.downloaded, saturated); tx = add(tx, bucket.uploaded, saturated);
            QSqlQuery write(database_);
            write.prepare("INSERT OR REPLACE INTO traffic(bucket_ms,interface_id,name,rx,tx,measured_ms,clock_adjusted,saturated) VALUES(?,?,?,?,?,?,?,?)");
            write.addBindValue(bucket.utcMinute); write.addBindValue(interval.interfaceId); write.addBindValue(interval.interfaceName);
            write.addBindValue(QString::number(rx)); write.addBindValue(QString::number(tx)); write.addBindValue(measured + bucket.measuredMs);
            write.addBindValue(adjusted); write.addBindValue(saturated);
            if (!write.exec()) return rollback(write.lastError().text());
        }
        last = interval.endUtcMs;
    }
    QSqlQuery prune(database_); prune.prepare("DELETE FROM traffic WHERE bucket_ms<?"); prune.addBindValue(minuteCutoff);
    if (!prune.exec()) return rollback(prune.lastError().text());
    const bool agePruned = previouslyPruned || prune.numRowsAffected() > 0;
    qint64 count = 0;
    {
        QSqlQuery query(database_);
        if (!query.exec("SELECT count(*) FROM traffic") || !query.next()) return rollback(query.lastError().text());
        count = query.value(0).toLongLong();
    }
    if (count > maximumBuckets_) {
        QSqlQuery trim(database_);
        trim.prepare("DELETE FROM traffic WHERE (bucket_ms,interface_id) IN (SELECT bucket_ms,interface_id FROM traffic ORDER BY bucket_ms,interface_id LIMIT ?)");
        trim.addBindValue(count - maximumBuckets_);
        if (!trim.exec()) return rollback(trim.lastError().text());
    }
    if ((agePruned || count > maximumBuckets_) && !setMetadata("pruned", "1")) return rollback(error_);
    if (!setMetadata("last_saved", QString::number(last)) || !setMetadata("last_batch", token)) return rollback(error_);
    if (!database_.commit()) return rollback(database_.lastError().text());
    return true;
}
HistoryResult HistoryStore::query(const HistoryQuery& request) {
    HistoryResult result; result.query = request; error_.clear();
    if (!isOpen()) { result.error = "History storage is not open with a supported schema."; return result; }
    const auto begin = request.from.startOfDay(request.zone);
    const auto end = request.through.addDays(1).startOfDay(request.zone);
    if (!request.zone.isValid() || !begin.isValid() || !end.isValid() || request.from > request.through
        || request.from.daysTo(request.through) > 1095) { result.error = "Choose a valid date range of at most three years."; return result; }
    QSqlQuery query(database_);
    query.prepare("SELECT bucket_ms,rx,tx,measured_ms,clock_adjusted,saturated,interface_id,name FROM traffic WHERE bucket_ms>=? AND bucket_ms<?"
                  + QString(request.interfaceId.isEmpty() ? "" : " AND interface_id=?")
                  + QString(request.idPrefix.isEmpty() ? "" : " AND substr(interface_id,1,?)=?") + " ORDER BY bucket_ms");
    query.addBindValue(begin.toMSecsSinceEpoch()); query.addBindValue(end.toMSecsSinceEpoch());
    if (!request.interfaceId.isEmpty()) query.addBindValue(request.interfaceId);
    if (!request.idPrefix.isEmpty()) { query.addBindValue(request.idPrefix.size()); query.addBindValue(request.idPrefix); }
    if (!query.exec()) { result.error = query.lastError().text(); return result; }
    std::map<QDate, HistoryRow> rows;
    std::map<QString, HistoryEntity> entities;
    while (query.next()) {
        auto date = QDateTime::fromMSecsSinceEpoch(query.value(0).toLongLong(), request.zone).date();
        if (request.monthly) date = QDate(date.year(), date.month(), 1);
        else if(request.weekly)date=date.addDays(1-date.dayOfWeek());
        auto& row = rows[date]; row.period = date;
        std::uint64_t rx = 0, tx = 0;
        bool durationValid = false;
        const auto measured = query.value(3).toLongLong(&durationValid);
        if (!unsignedValue(query.value(1), rx) || !unsignedValue(query.value(2), tx) || !durationValid || measured < 0
            || measured > std::numeric_limits<qint64>::max() - row.measuredMs) {
            result.error = "Corrupt history accounting data."; return result;
        }
        row.downloaded = add(row.downloaded, rx, row.saturated); row.uploaded = add(row.uploaded, tx, row.saturated);
        row.measuredMs += measured; row.clockAdjusted = row.clockAdjusted || query.value(4).toBool(); row.saturated = row.saturated || query.value(5).toBool();
        if (request.includeEntities) {
            auto id = query.value(6).toString();
            if (!entities.contains(id) && entities.size() >= 2047) { id = "_overflow"; result.entitiesLimited = true; }
            auto& entity = entities[id]; entity.id = id;
            entity.name = id == "_overflow" ? "Other applications (limit reached)" : query.value(7).toString();
            entity.downloaded = add(entity.downloaded, rx, entity.saturated); entity.uploaded = add(entity.uploaded, tx, entity.saturated);
            entity.saturated = entity.saturated || query.value(5).toBool();
        }
    }
    for (const auto& entry : rows) result.rows.push_back(entry.second);
    for (const auto& entry : entities) result.entities.push_back(entry.second);
    query.finish();
    if (!query.exec("SELECT interface_id,name FROM traffic GROUP BY interface_id ORDER BY max(bucket_ms) DESC LIMIT 256")) {
        result.error = query.lastError().text(); return result;
    }
    while (query.next()) result.interfaces.push_back({query.value(0).toString(), query.value(1).toString()});
    query.finish();
    if (!query.exec("SELECT min(bucket_ms) FROM traffic") || !query.next()) { result.error = query.lastError().text(); return result; }
    result.firstSavedUtcMs = query.value(0).toLongLong(); query.finish();
    result.lastSavedUtcMs = lastSavedUtcMs(); result.pruned = metadata("pruned") == "1";
    result.collectionLoss = metadata("collection_loss") == "1"; result.error = error_;
    return result;
}
bool HistoryStore::clear() {
    if (!isOpen()) return fail("History storage is not open with a supported schema.");
    error_.clear();
    if (!database_.transaction()) return fail(database_.lastError().text());
    if (!execute("DELETE FROM traffic") || !execute("DELETE FROM metadata") || !database_.commit()) {
        if (error_.isEmpty()) error_ = database_.lastError().text();
        database_.rollback(); return false;
    }
    return true;
}
bool HistoryStore::noteCollectionLoss() { return isOpen() && setMetadata("collection_loss", "1"); }
} // namespace netmeter
