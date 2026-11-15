#include "core/AppAccounting.h"
#include "core/Stopwatch.h"
#include "core/AlertRules.h"
#include "storage/Analytics.h"
#include "storage/HistoryService.h"
#include "storage/HistoryStore.h"
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <limits>
using namespace netmeter;
namespace {
TimePoint at(int ms){return TimePoint{}+std::chrono::milliseconds(ms);}
TrafficSample sample(int ms,double seconds=1){TrafficSample value;value.timestamp=at(ms);value.adapterId="wifi";value.state=SampleState::Valid;value.measuredSeconds=seconds;value.rxDelta=100;value.txDelta=40;value.downloadBps=100;value.uploadBps=40;return value;}
AppFrame frame(int ms,quint64 sequence){AppFrame value;value.epoch="epoch";value.sequence=sequence;value.timestamp=at(ms);value.interfaceId="wifi";value.seconds=1;value.entries={{"app","Example","/example",100,40}};return value;}
}
class FeatureTests:public QObject {
    Q_OBJECT
private slots:
    void appDuplicatesAndDiscontinuities(){
        AppAccounting accounting;auto value=frame(1000,1);QVERIFY(accounting.consume(value));QVERIFY(!accounting.consume(value));
        value=frame(3000,3);value.partial=true;QVERIFY(accounting.consume(value));QVERIFY(accounting.incomplete());
        QCOMPARE(accounting.applications().at("app").rx,std::uint64_t(200));QVERIFY(!accounting.applications().at("app").rateValid);
        value=frame(4000,4);value.seconds=60;QVERIFY(!accounting.consume(value));QCOMPARE(accounting.applications().at("app").rx,std::uint64_t(200));
        value=frame(5000,1);value.epoch="second";value.interfaceId="vpn";QVERIFY(accounting.consume(value));QCOMPARE(accounting.applications().at("app").rx,std::uint64_t(300));
        accounting.invalidateRates();QVERIFY(!accounting.applications().at("app").rateValid);accounting.reset();QVERIFY(accounting.applications().empty());
    }
    void appCapacityAndSaturation(){
        AppAccounting accounting;auto value=frame(1000,1);value.entries[0].rx=UINT64_MAX;QVERIFY(accounting.consume(value));value=frame(2000,2);QVERIFY(accounting.consume(value));QCOMPARE(accounting.applications().at("app").rx,UINT64_MAX);QVERIFY(accounting.incomplete());
        for(int n=0;n<2050;++n){value=frame(3000+n*1000,3+n);value.entries[0].id=std::to_string(n);QVERIFY(accounting.consume(value));}
        QCOMPARE(accounting.applications().size(),std::size_t(2048));QVERIFY(accounting.applications().contains("_overflow"));
    }
    void stopwatchBoundaryPauseAndGaps(){
        Stopwatch watch;watch.start(at(500));watch.receive(sample(1000));QCOMPARE(watch.reading(at(1000)).rx,std::uint64_t(0));
        watch.receive(sample(2000));watch.receive(sample(2000));QCOMPARE(watch.reading(at(2000)).rx,std::uint64_t(100));
        auto gap=sample(3000);gap.state=SampleState::Gap;watch.receive(gap);watch.pause(at(3500));watch.receive(sample(4000));
        watch.start(at(4500));watch.receive(sample(5000));watch.receive(sample(6000));const auto result=watch.reading(at(6500));
        QCOMPARE(result.rx,std::uint64_t(200));QCOMPARE(result.measured,2.0);QCOMPARE(result.elapsed,5.0);
        for(int n=0;n<40;++n)watch.lap(at(6500));QCOMPARE(watch.laps().size(),std::size_t(32));watch.reset();QCOMPARE(watch.reading(at(8000)).rx,std::uint64_t(0));QVERIFY(!watch.running());
    }
    void alertsSustainCooldownAndPause(){
        AlertRules rules;rules.configure({100,0,3,60,true});
        QVERIFY(rules.receive(sample(1000),at(1000)).empty());QVERIFY(rules.receive(sample(2000),at(2000)).empty());
        QCOMPARE(rules.receive(sample(3000),at(3000)),std::vector<TrafficAlert>{TrafficAlert::Download});
        for(int n=4;n<=62;++n)QVERIFY(rules.receive(sample(n*1000),at(n*1000)).empty());
        QCOMPARE(rules.receive(sample(63000),at(63000)),std::vector<TrafficAlert>{TrafficAlert::Download});
        auto pause=sample(64000);pause.state=SampleState::Paused;QVERIFY(rules.receive(pause,at(64000)).empty());
        QVERIFY(rules.receive(sample(65000),at(75000)).empty()); // Queued stale samples cannot alert.
    }
    void disconnectGraceAndInterfaceSwitch(){
        AlertRules rules;rules.configure({0,0,3,60,true});auto value=sample(1000);value.state=SampleState::Disconnected;
        for(int n=1;n<=5;++n){value.timestamp=at(n*1000);QVERIFY(rules.receive(value,value.timestamp).empty());}
        value.timestamp=at(6000);QCOMPARE(rules.receive(value,value.timestamp),std::vector<TrafficAlert>{TrafficAlert::Disconnected});
        value.adapterId="vpn";value.timestamp=at(7000);QVERIFY(rules.receive(value,value.timestamp).empty());
    }
    void billingCycles_data(){
        QTest::addColumn<QDate>("today");QTest::addColumn<int>("anchor");QTest::addColumn<QDate>("begin");QTest::addColumn<QDate>("end");
        QTest::newRow("leap-before")<<QDate(2024,2,28)<<31<<QDate(2024,1,31)<<QDate(2024,2,28);
        QTest::newRow("leap-anchor")<<QDate(2024,2,29)<<31<<QDate(2024,2,29)<<QDate(2024,3,30);
        QTest::newRow("nonleap")<<QDate(2025,2,28)<<31<<QDate(2025,2,28)<<QDate(2025,3,30);
        QTest::newRow("year")<<QDate(2025,1,1)<<15<<QDate(2024,12,15)<<QDate(2025,1,14);
    }
    void billingCycles(){QFETCH(QDate,today);QFETCH(int,anchor);QFETCH(QDate,begin);QFETCH(QDate,end);QCOMPARE(billingCycle(today,anchor),std::make_pair(begin,end));}
    void reportEscapingCoverageAndExactBytes(){
        HistoryResult current,previous;current.query.from=QDate(2024,2,1);current.query.through=QDate(2024,2,2);current.query.interfaceId="<script>&\"";
        previous.query=current.query;previous.query.from=QDate(2024,1,30);previous.query.through=QDate(2024,1,31);
        current.rows={{QDate(2024,2,1),UINT64_MAX,5,1000,false,false}};
        const auto html=reportHtml(current,previous);QVERIFY(html.contains("18446744073709551615"));QVERIFY(!html.contains("<script>"));QVERIFY(html.contains("&lt;script&gt;"));QVERIFY(html.contains("No saved samples"));QVERIFY(summarize(current).saturated);
        QCOMPARE(csvField("=HYPERLINK(\"bad\")"),QString("\"'=HYPERLINK(\"\"bad\"\")\""));
        current.error="Disk failure";QVERIFY(reportHtml(current,previous).isEmpty());
    }
    void quotaWarningsDeduplicateUntilNewCycle(){
        unsigned delivered=0;QCOMPARE(quotaCrossing(799,1000,80,delivered),0);QCOMPARE(quotaCrossing(800,1000,80,delivered),80);
        QCOMPARE(quotaCrossing(900,1000,80,delivered),0);QCOMPARE(quotaCrossing(1000,1000,80,delivered),100);
        QCOMPARE(quotaCrossing(0,1000,80,delivered),0);QCOMPARE(quotaCrossing(1200,1000,80,delivered),0);
        delivered=0;QCOMPARE(quotaCrossing(UINT64_MAX,UINT64_MAX,99,delivered),100);QCOMPARE(delivered,3U);
        QCOMPARE(quotaCrossing(UINT64_MAX-1,UINT64_MAX,99,delivered),0);
        delivered=0;QCOMPARE(quotaCrossing(0,0,80,delivered),0);
        delivered=0;QCOMPARE(quotaCrossing(950,1000,80,delivered,95),95);QCOMPARE(quotaCrossing(1000,1000,80,delivered,95),0);
    }
    void appHistoryDomainAndPrefixes(){
        QTemporaryDir dir;HistoryStore store;QVERIFY(store.open(dir.filePath("apps.sqlite")));const auto now=QDateTime(QDate(2024,3,1),QTime(12,0),QTimeZone::utc()).toMSecsSinceEpoch();
        const auto separator=QChar(0x1f);std::vector<HistoryInterval> rows{{now,1000,QString("wifi")+separator+"a","App A",100,50,false},{now,1000,QString("vpn")+separator+"a","App A",900,450,false},{now,1000,QString("wifi")+separator+"b","App B",200,100,false}};
        QVERIFY(store.append(rows,"one",365,now));HistoryQuery query;query.from=query.through=QDate(2024,3,1);query.zone=QTimeZone::utc();query.includeEntities=true;query.idPrefix=QString("wifi")+separator;
        const auto result=store.query(query);QVERIFY2(result.error.isEmpty(),qPrintable(result.error));QCOMPARE(result.entities.size(),std::size_t(2));QCOMPARE(summarize(result).rx,std::uint64_t(300));
    }
    void historyConsumersDoNotOverwriteEachOther(){
        QTemporaryDir dir;HistoryService service(dir.filePath("history.sqlite"));QSignalSpy spy(&service,&HistoryService::resultReady);
        for(int n=0;n<4;++n){HistoryQuery query;query.channel=n;query.requestId=100+n;query.from=query.through=QDate::currentDate();service.request(query);}
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(),4,5000);QSet<int> channels;
        for(const auto& values:spy)channels.insert(qvariant_cast<HistoryResult>(values[0]).query.channel);QCOMPARE(channels.size(),4);QVERIFY(service.stop().error.isEmpty());
    }
    void weeklyGroupingClipsRangeAcrossYear(){
        QTemporaryDir dir;HistoryStore store;QVERIFY(store.open(dir.filePath("history.sqlite")));
        const auto end=QDateTime(QDate(2025,1,6),QTime(12,0),QTimeZone::utc()).toMSecsSinceEpoch();
        QVERIFY(store.append({{end-7*86400000LL,1000,"wifi","Wi-Fi",100,10,false},{end-6*86400000LL,1000,"wifi","Wi-Fi",200,20,false},{end,1000,"wifi","Wi-Fi",300,30,false}},"one",365,end));
        HistoryQuery query;query.from=QDate(2024,12,31);query.through=QDate(2025,1,6);query.zone=QTimeZone::utc();query.weekly=true;
        const auto result=store.query(query);QVERIFY(result.error.isEmpty());QCOMPARE(result.rows.size(),std::size_t(2));QCOMPARE(result.rows[0].period,QDate(2024,12,30));QCOMPARE(result.rows[0].downloaded,std::uint64_t(200));QCOMPARE(result.rows[1].downloaded,std::uint64_t(300));
    }
};
QTEST_GUILESS_MAIN(FeatureTests)
#include "FeatureTests.moc"
