#include "storage/HistoryService.h"
#include "storage/HistoryStore.h"
#include <QFile>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest>
#include <limits>
#include <stdexcept>

using namespace netmeter;
namespace {
qint64 ms(const char* iso) { return QDateTime::fromString(QString::fromLatin1(iso), Qt::ISODateWithMs).toMSecsSinceEpoch(); }
HistoryQuery range(QDate from, QDate through, const QTimeZone& zone = QTimeZone::utc()) {
    HistoryQuery query; query.from = from; query.through = through; query.zone = zone; return query;
}
HistoryInterval interval(qint64 end, std::uint64_t rx, const QString& id = "wifi", qint64 duration = 1000) {
    return {end, duration, id, "Adapter " + id, rx, rx / 2, false};
}
bool sql(const QString& path, const QString& statement) {
    const auto name = QUuid::createUuid().toString(); bool success = false;
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", name); db.setDatabaseName(path);
        if (db.open()) { QSqlQuery query(db); success = query.exec(statement); }
        db.close();
    }
    QSqlDatabase::removeDatabase(name); return success;
}
QVariant scalar(const QString& path, const QString& statement) {
    const auto name = QUuid::createUuid().toString(); QVariant value;
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", name); db.setDatabaseName(path);
        if (db.open()) { QSqlQuery query(db); if (query.exec(statement) && query.next()) value = query.value(0); }
        db.close();
    }
    QSqlDatabase::removeDatabase(name); return value;
}
}
class HistoryTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QTemporaryDir directory;
        qInfo() << "Qt SQLite runtime:" << scalar(directory.filePath("version.sqlite"), "SELECT sqlite_version()").toString();
    }
    void splitConservesUnsignedBytesAcrossMidnight() {
        const auto maximum = std::numeric_limits<std::uint64_t>::max();
        auto sample = interval(ms("2024-02-29T00:00:00.001Z"), maximum, "wifi", 3);
        sample.uploaded = 7;
        const auto split = splitHistoryInterval(sample);
        QCOMPARE(split.size(), std::size_t(2));
        QCOMPARE(split[0].measuredMs, qint64(2)); QCOMPARE(split[1].measuredMs, qint64(1));
        QCOMPARE(split[0].downloaded + split[1].downloaded, maximum);
        QCOMPARE(split[0].uploaded + split[1].uploaded, std::uint64_t(7));
        QCOMPARE(split[1].utcMinute - split[0].utcMinute, qint64(60000));
        sample.measuredMs = 0; QVERIFY_EXCEPTION_THROWN(splitHistoryInterval(sample), std::invalid_argument);
        sample.measuredMs = 60001; QVERIFY_EXCEPTION_THROWN(splitHistoryInterval(sample), std::invalid_argument);
    }
    void persistenceIdempotencyAndMonthlyFiltering() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite");
        const auto now = ms("2024-03-02T12:00:00.000Z");
        {
            HistoryStore store; QVERIFY2(store.open(path), qPrintable(store.error()));
            const std::vector<HistoryInterval> batch{
                interval(ms("2024-02-28T12:00:01.000Z"), 100),
                interval(ms("2024-02-29T00:00:00.500Z"), 5),
                interval(ms("2024-03-01T12:00:01.000Z"), 200, "ethernet")};
            QVERIFY2(store.append(batch, "batch-one", 365, now), qPrintable(store.error()));
            QVERIFY(store.append(batch, "batch-one", 365, now)); // Retry must not double charge.
            auto query = range(QDate(2024, 2, 1), QDate(2024, 3, 31)); query.monthly = true;
            const auto result = store.query(query); QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
            QCOMPARE(result.rows.size(), std::size_t(2));
            QCOMPARE(result.rows[0].downloaded, std::uint64_t(105));
            QCOMPARE(result.rows[1].downloaded, std::uint64_t(200));
            query.interfaceId = "wifi";
            const auto wifi = store.query(query); QCOMPARE(wifi.rows.size(), std::size_t(1));
            QCOMPARE(wifi.rows[0].downloaded, std::uint64_t(105));
        }
        HistoryStore reopened; QVERIFY(reopened.open(path));
        const auto daily = reopened.query(range(QDate(2024, 2, 28), QDate(2024, 2, 29)));
        QCOMPARE(daily.rows.size(), std::size_t(2));
        QCOMPARE(daily.rows[0].downloaded, std::uint64_t(102));
        QCOMPARE(daily.rows[1].downloaded, std::uint64_t(3));
        QVERIFY(reopened.clear());
        QVERIFY(reopened.query(range(QDate(2024, 2, 28), QDate(2024, 3, 31))).rows.empty());
    }
    void timezonesDstAndYearBoundary() {
        QTemporaryDir directory; HistoryStore store; QVERIFY(store.open(directory.filePath("history.sqlite")));
        const auto now = ms("2024-03-15T12:00:00.000Z");
        QVERIFY(store.append({interval(ms("2024-03-10T04:59:59.000Z"), 1), interval(ms("2024-03-10T05:00:01.000Z"), 2),
                              interval(ms("2024-03-11T03:59:59.000Z"), 4), interval(ms("2024-03-11T04:00:01.000Z"), 8)}, "dst", 365, now));
        const QTimeZone ny("America/New_York"); QVERIFY(ny.isValid());
        const auto local = store.query(range(QDate(2024, 3, 10), QDate(2024, 3, 10), ny));
        QVERIFY2(local.error.isEmpty(), qPrintable(local.error));
        QCOMPARE(local.rows.size(), std::size_t(1)); QCOMPARE(local.rows[0].downloaded, std::uint64_t(6));
        QCOMPARE(QDate(2024, 3, 10).startOfDay(ny).secsTo(QDate(2024, 3, 11).startOfDay(ny)), qint64(23 * 3600));
        QVERIFY(store.append({interval(ms("2023-12-31T18:00:00.500Z"), 11)}, "year", 365, now));
        auto query = range(QDate(2023, 12, 31), QDate(2024, 1, 1), QTimeZone("Asia/Dhaka")); query.monthly = true;
        const auto year = store.query(query); QCOMPARE(year.rows.size(), std::size_t(2));
        QCOMPARE(year.rows[0].downloaded, std::uint64_t(5)); QCOMPARE(year.rows[1].downloaded, std::uint64_t(6));
    }
    void boundsRetentionAndIdleAreExplicit() {
        QTemporaryDir directory; HistoryStore store(3); QVERIFY(store.open(directory.filePath("history.sqlite")));
        const auto now = ms("2024-03-15T12:00:00.000Z");
        std::vector<HistoryInterval> batch{interval(ms("2023-01-01T12:00:01.000Z"), 900)};
        for (int i = 0; i < 5; ++i) batch.push_back(interval(now - (5 - i) * 60000, i == 4 ? 0 : 10));
        QVERIFY(store.append(batch, "bounded", 30, now));
        const auto result = store.query(range(QDate(2024, 3, 15), QDate(2024, 3, 15)));
        QVERIFY(result.pruned); QCOMPARE(result.rows.size(), std::size_t(1));
        QCOMPARE(result.rows[0].downloaded, std::uint64_t(20)); QCOMPARE(result.rows[0].measuredMs, qint64(3000));
        QVERIFY(store.query(range(QDate(2023, 1, 1), QDate(2023, 1, 1))).rows.empty());
        QVERIFY(store.clear());
        QVERIFY(store.append({interval(now, 0)}, "idle", 30, now));
        const auto idle = store.query(range(QDate(2024, 3, 15), QDate(2024, 3, 15)));
        QCOMPARE(idle.rows.size(), std::size_t(1)); QCOMPARE(idle.rows[0].downloaded, std::uint64_t(0));
        QVERIFY(store.noteCollectionLoss()); QVERIFY(store.query(idle.query).collectionLoss);
    }
    void saturationCorruptionAndAtomicFailure() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite"); HistoryStore store; QVERIFY(store.open(path));
        const auto now = ms("2024-03-15T12:00:00.000Z");
        const auto maximum = std::numeric_limits<std::uint64_t>::max();
        QVERIFY(store.append({interval(now, maximum)}, "max", 365, now));
        auto query = range(QDate(2024, 3, 15), QDate(2024, 3, 15));
        QCOMPARE(store.query(query).rows[0].downloaded, maximum);
        auto invalid = interval(now, 40); invalid.measuredMs = 0;
        QVERIFY(!store.append({interval(now, 1), invalid}, "rollback", 365, now));
        QVERIFY(!store.query(query).rows[0].saturated); // The partial batch was rolled back.
        QVERIFY(store.append({interval(now, 1)}, "overflow", 365, now));
        QVERIFY(store.query(query).rows[0].saturated); QCOMPARE(store.query(query).rows[0].downloaded, maximum);
        QVERIFY(sql(path, "UPDATE traffic SET rx='not-an-integer'"));
        QVERIFY(!store.query(query).error.isEmpty());
    }
    void futureSchemaAndForeignDatabaseArePreserved() {
        QTemporaryDir directory; const auto path = directory.filePath("future.sqlite");
        QVERIFY(sql(path, "CREATE TABLE marker(value TEXT)")); QVERIFY(sql(path, "INSERT INTO marker VALUES('preserve-me')"));
        QVERIFY(sql(path, "PRAGMA user_version=42"));
        HistoryStore store; QVERIFY(!store.open(path)); QVERIFY(!store.isOpen());
        QVERIFY(store.error().contains("Unsupported")); QVERIFY(!store.clear());
        QVERIFY(!store.append({interval(100000, 2)}, "no-write", 365, 100000));
        QCOMPARE(scalar(path, "SELECT value FROM marker").toString(), QString("preserve-me"));
        QCOMPARE(scalar(path, "PRAGMA user_version").toInt(), 42);
        const auto foreign = directory.filePath("foreign.sqlite"); QVERIFY(sql(foreign, "CREATE TABLE unrelated(id INTEGER)"));
        QVERIFY(!store.open(foreign)); QVERIFY(store.error().contains("Unrecognized"));
    }
    void busyWriteCanRetryWithoutDoubleCounting() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite"); HistoryStore store; QVERIFY(store.open(path));
        const auto name = QUuid::createUuid().toString();
        {
            auto lock = QSqlDatabase::addDatabase("QSQLITE", name); lock.setDatabaseName(path); QVERIFY(lock.open());
            { QSqlQuery query(lock); QVERIFY(query.exec("BEGIN IMMEDIATE")); }
            const auto now = ms("2024-03-15T12:00:00.000Z");
            QVERIFY(!store.append({interval(now, 123)}, "retry", 365, now)); QVERIFY(!store.error().isEmpty());
            QVERIFY(lock.rollback());
            QVERIFY(store.append({interval(now, 123)}, "retry", 365, now));
            QVERIFY(store.append({interval(now, 123)}, "retry", 365, now));
            QCOMPARE(store.query(range(QDate(2024, 3, 15), QDate(2024, 3, 15))).rows[0].downloaded, std::uint64_t(123));
            lock.close();
        }
        QSqlDatabase::removeDatabase(name);
    }
    void workerPersistsOnlyAcceptedDeltasAcrossRestart() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite");
        const auto start = Clock::now() + std::chrono::seconds(1);
        const auto utc = QDateTime::currentDateTimeUtc();
        {
            HistoryService service(path); QSignalSpy results(&service, &HistoryService::resultReady);
            MonitorUpdate update; update.adapterName = "Wi-Fi"; update.sample.adapterId = "wifi"; update.sample.measuredSeconds = 1;
            for (int i = 0; i < 5; ++i) {
                update.sample.timestamp = start + std::chrono::seconds(i);
                update.sample.state = i == 1 || i == 4 ? SampleState::Valid : i == 2 ? SampleState::Paused : SampleState::WarmingUp;
                update.sample.rxDelta = i == 1 ? 100 : i == 4 ? 200 : 99999;
                update.sample.txDelta = 50;
                update.session.started = i < 3 ? start : start + std::chrono::seconds(3); // Session reset does not erase saved usage.
                service.record(update, utc.addSecs(i), update.sample.timestamp);
                service.record(update, utc.addSecs(i), update.sample.timestamp); // Duplicate delivery is ignored.
            }
            auto query = range(utc.date().addDays(-1), utc.date().addDays(1)); query.requestId = 1; service.request(query);
            QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(), 4000);
            const auto result = qvariant_cast<HistoryResult>(results.last().first()); QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
            QCOMPARE(result.rows.size(), std::size_t(1)); QCOMPARE(result.rows[0].downloaded, std::uint64_t(300));
            const auto status = service.stop(); QVERIFY2(status.error.isEmpty(), qPrintable(status.error)); QCOMPARE(status.pending, 0);
        }
        HistoryService reopened(path); QSignalSpy results(&reopened, &HistoryService::resultReady);
        auto query = range(utc.date().addDays(-1), utc.date().addDays(1)); query.requestId = 2; reopened.request(query);
        QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(), 4000);
        QCOMPARE(qvariant_cast<HistoryResult>(results.last().first()).rows[0].downloaded, std::uint64_t(300));
        reopened.clear(); query.requestId = 3; reopened.request(query);
        QTRY_VERIFY_WITH_TIMEOUT(qvariant_cast<HistoryResult>(results.last().first()).query.requestId == 3, 4000);
        QVERIFY(qvariant_cast<HistoryResult>(results.last().first()).rows.empty());
    }
    void workerQueueIsBoundedAndFailureVisible() {
        QTemporaryDir directory; QFile blocker(directory.filePath("not-a-directory")); QVERIFY(blocker.open(QIODevice::WriteOnly)); blocker.close();
        HistoryService service(blocker.fileName() + "/history.sqlite");
        const auto start = Clock::now() + std::chrono::seconds(1); const auto utc = QDateTime::currentDateTimeUtc();
        MonitorUpdate update; update.sample.adapterId = "wifi"; update.sample.state = SampleState::Valid; update.sample.measuredSeconds = 0.5; update.sample.rxDelta = 1;
        for (std::size_t i = 0; i < HistoryService::maximumPending + 7; ++i) {
            update.sample.timestamp = start + std::chrono::milliseconds(500 * i);
            service.record(update, utc.addMSecs(static_cast<qint64>(500 * i)), update.sample.timestamp);
        }
        const auto status = service.stop(); QCOMPARE(status.pending, int(HistoryService::maximumPending));
        QCOMPARE(status.dropped, quint64(7)); QVERIFY(!status.error.isEmpty());
    }
    void shutdownFlushesQueuedAndRetriedRecords() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite");
        HistoryService service(path); QSignalSpy statuses(&service, &HistoryService::statusChanged);
        QTRY_VERIFY_WITH_TIMEOUT(!statuses.isEmpty() && qvariant_cast<HistoryStatus>(statuses.last().first()).ready, 4000);
        const auto start = Clock::now() + std::chrono::seconds(2); const auto utc = QDateTime::currentDateTimeUtc();
        MonitorUpdate update; update.sample.adapterId = "wifi"; update.sample.state = SampleState::Valid; update.sample.measuredSeconds = 1;
        const auto name = QUuid::createUuid().toString();
        {
            auto locker = QSqlDatabase::addDatabase("QSQLITE", name); locker.setDatabaseName(path); QVERIFY(locker.open());
            { QSqlQuery query(locker); QVERIFY(query.exec("BEGIN IMMEDIATE")); }
            update.sample.timestamp = start; update.sample.rxDelta = 7; service.record(update, utc, start);
            service.request(range(utc.date().addDays(-1), utc.date().addDays(1)));
            QTRY_VERIFY_WITH_TIMEOUT(!qvariant_cast<HistoryStatus>(statuses.last().first()).error.isEmpty(), 4000);
            update.sample.timestamp += std::chrono::seconds(1); update.sample.rxDelta = 11;
            service.record(update, utc.addSecs(1), update.sample.timestamp);
            QVERIFY(locker.rollback()); locker.close();
        }
        QSqlDatabase::removeDatabase(name);
        const auto final = service.stop(); QVERIFY2(final.error.isEmpty(), qPrintable(final.error)); QCOMPARE(final.pending, 0);
        HistoryStore store; QVERIFY(store.open(path));
        const auto result = store.query(range(utc.date().addDays(-1), utc.date().addDays(1)));
        QCOMPARE(result.rows[0].downloaded, std::uint64_t(18));
    }
    void recordingToggleStartsWithACompleteInterval() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite");
        HistoryService service(path, false); const auto start = Clock::now(); const auto utc = QDateTime::currentDateTimeUtc();
        MonitorUpdate update; update.sample.adapterId = "wifi"; update.sample.state = SampleState::Valid; update.sample.measuredSeconds = 1;
        update.sample.timestamp = start + std::chrono::milliseconds(100); update.sample.rxDelta = 999;
        service.record(update, utc.addMSecs(100), update.sample.timestamp);
        service.configure(true, 365);
        update.sample.timestamp += std::chrono::milliseconds(100); service.record(update, utc.addMSecs(200), update.sample.timestamp);
        update.sample.timestamp += std::chrono::seconds(1); update.sample.rxDelta = 77;
        service.record(update, utc.addMSecs(1200), update.sample.timestamp);
        QCOMPARE(service.stop().pending, 0);
        HistoryStore store; QVERIFY(store.open(path));
        const auto result = store.query(range(utc.date().addDays(-1), utc.date().addDays(1)));
        QCOMPARE(result.rows.size(), std::size_t(1)); QCOMPARE(result.rows[0].downloaded, std::uint64_t(77));
    }
    void retentionChangeAppliesWithoutNewTraffic() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite"); const auto utc = QDateTime::currentDateTimeUtc();
        {
            HistoryStore store; QVERIFY(store.open(path));
            QVERIFY(store.append({interval(utc.addDays(-60).toMSecsSinceEpoch(), 70)}, "old", 365, utc.toMSecsSinceEpoch()));
        }
        HistoryService service(path, false, 365); QSignalSpy results(&service, &HistoryService::resultReady);
        auto query = range(utc.date().addDays(-90), utc.date()); query.requestId = 1; service.request(query);
        QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(), 4000);
        QCOMPARE(qvariant_cast<HistoryResult>(results.last().first()).rows.size(), std::size_t(1));
        service.configure(false, 30); query.requestId = 2; service.request(query);
        QTRY_VERIFY_WITH_TIMEOUT(qvariant_cast<HistoryResult>(results.last().first()).query.requestId == 2, 4000);
        const auto result = qvariant_cast<HistoryResult>(results.last().first()); QVERIFY(result.rows.empty()); QVERIFY(result.pruned);
    }
    void wallClockChangeKeepsBytesAndMarksDateUncertainty() {
        QTemporaryDir directory; HistoryService service(directory.filePath("history.sqlite")); QSignalSpy results(&service, &HistoryService::resultReady);
        const auto start = Clock::now() + std::chrono::seconds(2); const auto utc = QDateTime::currentDateTimeUtc();
        MonitorUpdate update; update.sample.adapterId = "wifi"; update.sample.state = SampleState::Valid; update.sample.measuredSeconds = 1; update.sample.rxDelta = 10;
        update.sample.timestamp = start; service.record(update, utc, start);
        update.sample.timestamp += std::chrono::seconds(1); service.record(update, utc.addSecs(3601), update.sample.timestamp);
        auto query = range(utc.date().addDays(-1), utc.date().addDays(2)); service.request(query);
        QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(), 4000);
        const auto result = qvariant_cast<HistoryResult>(results.last().first());
        std::uint64_t bytes = 0; bool adjusted = false;
        for (const auto& row : result.rows) { bytes += row.downloaded; adjusted = adjusted || row.clockAdjusted; }
        QCOMPARE(bytes, std::uint64_t(20)); QVERIFY(adjusted);
    }
    void samplerTimestampSurvivesDelayedUiAndClockChange() {
        QTemporaryDir directory; HistoryService service(directory.filePath("history.sqlite")); QSignalSpy results(&service, &HistoryService::resultReady);
        const auto utc = QDateTime(QDateTime::currentDateTimeUtc().date(), QTime(12, 0), QTimeZone::utc());
        MonitorUpdate update; update.sample.timestamp = Clock::now() + std::chrono::seconds(2);
        update.sample.adapterId = "wifi"; update.sample.state = SampleState::Valid; update.sample.measuredSeconds = 1; update.sample.rxDelta = 88;
        update.observedUtc = std::chrono::system_clock::time_point(std::chrono::milliseconds(utc.toMSecsSinceEpoch()));
        service.record(update, utc.addDays(2), update.sample.timestamp + std::chrono::hours(24));
        service.request(range(utc.date(), utc.date())); QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(), 4000);
        const auto result = qvariant_cast<HistoryResult>(results.last().first());
        QCOMPARE(result.rows.size(), std::size_t(1)); QCOMPARE(result.rows[0].downloaded, std::uint64_t(88));
    }
    void subMillisecondAcceptedIntervalKeepsItsBytes() {
        QTemporaryDir directory; const auto path = directory.filePath("history.sqlite"); HistoryService service(path);
        const auto utc = QDateTime::currentDateTimeUtc();
        MonitorUpdate update; update.sample.timestamp = Clock::now() + std::chrono::seconds(2);
        update.sample.adapterId = "wifi"; update.sample.state = SampleState::Valid; update.sample.measuredSeconds = 0.0001;
        update.sample.rxDelta = 13; service.record(update, utc, update.sample.timestamp);
        QCOMPARE(service.stop().pending, 0);
        HistoryStore store; QVERIFY(store.open(path)); const auto result = store.query(range(utc.date().addDays(-1), utc.date().addDays(1)));
        QCOMPARE(result.rows.size(), std::size_t(1)); QCOMPARE(result.rows[0].downloaded, std::uint64_t(13));
        QCOMPARE(result.rows[0].measuredMs, qint64(1));
    }
};
QTEST_GUILESS_MAIN(HistoryTests)
#include "HistoryTests.moc"
