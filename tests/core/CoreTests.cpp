#include "core/AdapterSelector.h"
#include "core/RateCalculator.h"
#include "core/SampleBuffer.h"
#include "core/SamplingEngine.h"
#include "core/SessionTracker.h"
#include "core/UnitFormatter.h"
#include <QtTest>
#include <limits>

using namespace netmeter;
namespace {
TimePoint at(int milliseconds) { return TimePoint{} + std::chrono::milliseconds(milliseconds); }
NetworkSnapshot snapshot(int ms, std::uint64_t rx, std::uint64_t tx, const std::string& id = "a", bool up = true) {
    return {{{id, "Test interface", up, false, NetworkCounters{id, rx, tx, at(ms)}}}, id, {}};
}
}
class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void rates_data() {
        QTest::addColumn<int>("elapsedMs");
        QTest::addColumn<qulonglong>("rxDelta");
        QTest::addColumn<qulonglong>("txDelta");
        QTest::newRow("idle") << 1000 << qulonglong(0) << qulonglong(0);
        QTest::newRow("constant") << 1000 << qulonglong(1024) << qulonglong(512);
        QTest::newRow("jitter") << 1375 << qulonglong(5500) << qulonglong(2750);
        QTest::newRow("burst") << 500 << qulonglong(10000000) << qulonglong(4000000);
        QTest::newRow("delayed") << 4999 << qulonglong(32000) << qulonglong(16000);
    }
    void rates() {
        QFETCH(int, elapsedMs); QFETCH(qulonglong, rxDelta); QFETCH(qulonglong, txDelta);
        RateCalculator rates;
        QCOMPARE(rates.consume({"a", 100, 50, at(0)}).state, SampleState::WarmingUp);
        const auto sample = rates.consume({"a", 100 + rxDelta, 50 + txDelta, at(elapsedMs)});
        QVERIFY(sample.valid());
        QCOMPARE(sample.downloadBps, static_cast<double>(rxDelta) * 1000 / elapsedMs);
        QCOMPARE(sample.uploadBps, static_cast<double>(txDelta) * 1000 / elapsedMs);
        QCOMPARE(sample.rxDelta, rxDelta);
        QCOMPARE(sample.measuredSeconds, elapsedMs / 1000.0);
    }
    void discontinuities_data() {
        QTest::addColumn<int>("ms"); QTest::addColumn<qulonglong>("rx");
        QTest::addColumn<qulonglong>("tx"); QTest::addColumn<QString>("id");
        QTest::addColumn<int>("state");
        QTest::newRow("zero-time") << 0 << qulonglong(200) << qulonglong(200) << "a" << int(SampleState::Gap);
        QTest::newRow("backwards-time") << -1 << qulonglong(200) << qulonglong(200) << "a" << int(SampleState::Gap);
        QTest::newRow("sleep-resume") << 60000 << qulonglong(100000000) << qulonglong(100000000) << "a" << int(SampleState::Gap);
        QTest::newRow("rx-reset") << 1000 << qulonglong(0) << qulonglong(200) << "a" << int(SampleState::CounterReset);
        QTest::newRow("tx-reset") << 1000 << qulonglong(200) << qulonglong(0) << "a" << int(SampleState::CounterReset);
        QTest::newRow("switch") << 1000 << qulonglong(1000000) << qulonglong(1000000) << "b" << int(SampleState::WarmingUp);
    }
    void discontinuities() {
        QFETCH(int, ms); QFETCH(qulonglong, rx); QFETCH(qulonglong, tx); QFETCH(QString, id); QFETCH(int, state);
        RateCalculator rates;
        rates.consume({"a", 100, 100, at(0)});
        const auto rejected = rates.consume({id.toStdString(), rx, tx, at(ms)});
        QCOMPARE(int(rejected.state), state);
        QCOMPARE(rejected.rxDelta, std::uint64_t(0));
        QCOMPARE(rejected.downloadBps, 0.0);
        const auto resumed = rates.consume({id.toStdString(), rx + 100, tx + 10, at(ms + 1000)});
        QVERIFY(resumed.valid());
        QCOMPARE(resumed.downloadBps, 100.0);
    }
    void largeCounters() {
        RateCalculator rates;
        const auto top = std::numeric_limits<std::uint64_t>::max();
        rates.consume({"a", top - 100, top - 200, at(0)});
        const auto sample = rates.consume({"a", top, top, at(1000)});
        QCOMPARE(sample.rxDelta, std::uint64_t(100));
        QCOMPARE(sample.txDelta, std::uint64_t(200));
        QCOMPARE(rates.consume({"a", 0, 0, at(2000)}).state, SampleState::CounterReset);
    }
    void suspendWhenSteadyClockExcludesSleep() {
        RateCalculator rates;
        rates.consume({"a", 100, 100, at(0), std::chrono::seconds(100)});
        const auto resumed = rates.consume({"a", 100000, 100000, at(1000), std::chrono::seconds(161)});
        QCOMPARE(resumed.state, SampleState::Gap);
        QCOMPARE(resumed.rxDelta, std::uint64_t(0));
        const auto continuous = rates.consume({"a", 100100, 100010, at(2000), std::chrono::seconds(162)});
        QVERIFY(continuous.valid());
        QCOMPARE(continuous.downloadBps, 100.0);
    }
    void selectionPolicy() {
        auto data = snapshot(0, 0, 0);
        data.adapters.push_back({"vpn", "VPN", true, false, {}});
        data.primary = "vpn";
        QCOMPARE(AdapterSelector::select(data, "")->id, std::string("vpn"));
        QCOMPARE(AdapterSelector::select(data, "a")->id, std::string("a"));
        QVERIFY(!AdapterSelector::select(data, "missing"));
        data.adapters[1].up = false;
        QCOMPARE(AdapterSelector::select(data, "")->id, std::string("a"));
        data.adapters[0].loopback = true;
        QCOMPARE(AdapterSelector::select(data, "")->id, std::string("vpn"));
        QVERIFY(!AdapterSelector::select(data, "")->up);
        QVERIFY(AdapterSelector::select(data, "a"));
    }
    void engineRecoveryAndAccounting() {
        SamplingEngine engine;
        engine.resetSession(at(0));
        QCOMPARE(engine.process(snapshot(0, 100, 100), at(0)).sample.state, SampleState::WarmingUp);
        auto result = engine.process(snapshot(1000, 1124, 612), at(1000));
        QCOMPARE(result.session.downloaded, std::uint64_t(1024));
        QCOMPARE(result.session.uploaded, std::uint64_t(512));
        QCOMPARE(engine.process({}, at(2000)).sample.state, SampleState::Unavailable);
        QCOMPARE(engine.process(snapshot(3000, 100000, 100000), at(3000)).sample.state, SampleState::WarmingUp);
        QCOMPARE(engine.process(snapshot(4000, 100100, 100010, "a", false), at(4000)).sample.state, SampleState::Disconnected);
        QCOMPARE(engine.process(snapshot(5000, 200000, 200000), at(5000)).sample.state, SampleState::WarmingUp);
        engine.setPaused(true);
        QCOMPARE(engine.process(snapshot(6000, 300000, 300000), at(6000)).sample.state, SampleState::Paused);
        engine.setPaused(false);
        QCOMPARE(engine.process(snapshot(7000, 400000, 400000), at(7000)).sample.state, SampleState::WarmingUp);
        result = engine.process(snapshot(8000, 400100, 400010), at(8000));
        QCOMPARE(result.session.downloaded, std::uint64_t(1124));
        QCOMPARE(result.session.elapsedSeconds, 8.0);
        QCOMPARE(result.session.peakDownloadBps, 1024.0);
        engine.resetSession(at(8000));
        result = engine.process(snapshot(9000, 900000, 900000), at(9000));
        QVERIFY(!result.sample.valid());
        QCOMPARE(result.session.downloaded, std::uint64_t(0));
        QCOMPARE(result.session.elapsedSeconds, 1.0);
    }
    void errorsAndConfiguration() {
        SamplingEngine engine;
        engine.process(snapshot(0, 0, 0), at(0));
        auto error = snapshot(1000, 100, 100);
        error.error = "permission denied";
        QCOMPARE(engine.process(error, at(1000)).sample.state, SampleState::Error);
        QCOMPARE(engine.process(snapshot(2000, 1000, 1000), at(2000)).sample.state, SampleState::WarmingUp);
        engine.configure("missing", 2000);
        QCOMPARE(engine.process(snapshot(3000, 2000, 2000), at(3000)).sample.state, SampleState::Unavailable);
        engine.configure("a", 2000);
        engine.process(snapshot(4000, 3000, 3000), at(4000));
        QCOMPARE(engine.process(snapshot(9500, 4000, 4000), at(9500)).sample.state, SampleState::Valid);
        auto invalid = snapshot(10000, 5000, 5000);
        invalid.adapters.front().counters->id = "wrong-interface";
        QCOMPARE(engine.process(invalid, at(10000)).sample.state, SampleState::Unavailable);
    }
    void saturationAndInvalidSamples() {
        SessionTracker tracker(at(0));
        TrafficSample sample;
        sample.state = SampleState::Valid;
        sample.rxDelta = std::numeric_limits<std::uint64_t>::max();
        tracker.add(sample);
        sample.rxDelta = 100;
        tracker.add(sample);
        QCOMPARE(tracker.stats(at(1000)).downloaded, std::numeric_limits<std::uint64_t>::max());
        sample.state = SampleState::Gap;
        sample.txDelta = 999;
        tracker.add(sample);
        QCOMPARE(tracker.stats(at(1000)).uploaded, std::uint64_t(0));
    }
    void bufferBoundedAndOrdered() {
        SampleBuffer buffer;
        TrafficSample sample;
        for (int i = 0; i < 10000; ++i) { sample.timestamp = at(i); buffer.append(sample); }
        QCOMPARE(buffer.samples().size(), SampleBuffer::capacity);
        sample.timestamp = at(100000);
        buffer.append(sample);
        QCOMPARE(buffer.samples().size(), std::size_t(1));
        sample.timestamp = at(0);
        buffer.append(sample);
        QCOMPARE(buffer.samples().size(), std::size_t(1));
        for (int i = 1; i <= 200; ++i) { sample.timestamp = at(i * 500); buffer.append(sample); }
        QCOMPARE(buffer.samples().size(), std::size_t(121));
    }
    void unitFormatting() {
        QCOMPARE(formatRate(1024), QString("1.00 KiB/s"));
        QCOMPARE(formatRate(125000, true), QString("1.00 Mbit/s"));
        QCOMPARE(formatRate(0), QString("0 B/s"));
        QCOMPARE(formatRate(-1), QString::fromUtf8("—"));
        QCOMPARE(formatRate(std::numeric_limits<double>::infinity()), QString::fromUtf8("—"));
    }
    void measuredTimeAndInterfaceAccounting() {
        SamplingEngine engine;
        engine.resetSession(at(0));
        engine.process(snapshot(0, 100, 100), at(0));
        auto result = engine.process(snapshot(2000, 1100, 300), at(2000));
        QCOMPARE(result.session.measuredSeconds, 2.0);
        QCOMPARE(result.session.validSamples, std::uint64_t(1));
        QCOMPARE(result.session.interfaces.size(), std::size_t(1));
        engine.process(snapshot(3000, 90000, 90000, "b"), at(3000));
        result = engine.process(snapshot(4500, 90300, 90600, "b"), at(4500));
        QCOMPARE(result.session.downloaded, std::uint64_t(1300));
        QCOMPARE(result.session.measuredSeconds, 3.5);
        QCOMPARE(result.session.interfaces.size(), std::size_t(2));
        QCOMPARE(result.session.interfaces[0].downloaded, std::uint64_t(1000));
        QCOMPARE(result.session.interfaces[1].measuredSeconds, 1.5);
        QCOMPARE(result.session.interfaces[1].name, std::string("Test interface"));
        engine.setPaused(true);
        result = engine.process(snapshot(10000, 100000, 100000, "b"), at(10000));
        QCOMPARE(result.session.elapsedSeconds, 10.0);
        QCOMPARE(result.session.measuredSeconds, 3.5);
        QCOMPARE(result.session.validSamples, std::uint64_t(2));
        engine.resetSession(at(10000));
        result = engine.process(snapshot(11000, 101000, 101000, "b"), at(11000));
        QVERIFY(result.session.interfaces.empty());
        QCOMPARE(result.session.measuredSeconds, 0.0);
        QCOMPARE(result.session.started, at(10000));
    }
    void boundedInterfaceBreakdown() {
        SessionTracker tracker(at(0));
        TrafficSample sample;
        sample.state = SampleState::Valid;
        sample.rxDelta = 10;
        sample.txDelta = 5;
        sample.measuredSeconds = 1;
        for (std::size_t i = 0; i < SessionTracker::maximumInterfaces + 5; ++i) {
            sample.adapterId = std::to_string(i);
            tracker.add(sample, "Interface " + std::to_string(i));
        }
        const auto stats = tracker.stats(at(200000));
        QCOMPARE(stats.interfaces.size(), SessionTracker::maximumInterfaces);
        QVERIFY(stats.interfaceBreakdownLimited);
        QCOMPARE(stats.downloaded, (SessionTracker::maximumInterfaces + 5) * 10);
        QCOMPARE(stats.measuredSeconds, double(SessionTracker::maximumInterfaces + 5));
        sample.adapterId = "0";
        tracker.add(sample, "Renamed interface");
        QCOMPARE(tracker.stats(at(201000)).interfaces.front().downloaded, std::uint64_t(20));
        tracker.reset(at(202000));
        QVERIFY(!tracker.stats(at(202000)).interfaceBreakdownLimited);
    }
    void longGraphRetentionStaysBounded() {
        SampleBuffer buffer(std::chrono::seconds(900), 1802);
        TrafficSample sample;
        for (int i = 0; i < 10000; ++i) { sample.timestamp = at(i * 500); buffer.append(sample); }
        QCOMPARE(buffer.samples().size(), std::size_t(1801));
        sample.timestamp += std::chrono::minutes(20);
        buffer.append(sample);
        QCOMPARE(buffer.samples().size(), std::size_t(1));
    }
};
QTEST_GUILESS_MAIN(CoreTests)
#include "CoreTests.moc"
