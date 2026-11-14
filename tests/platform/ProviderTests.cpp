#include "core/INetworkProvider.h"
#include <QtTest>
#include <set>

using namespace netmeter;
class ProviderTests : public QObject {
    Q_OBJECT
private slots:
    void liveSnapshot() {
        auto provider = makeNetworkProvider();
        const auto before = Clock::now();
        const auto snapshot = provider->snapshot();
        const auto after = Clock::now();
        QVERIFY2(snapshot.error.empty(), snapshot.error.c_str());
        QVERIFY(after - before < std::chrono::seconds(5));
        if (snapshot.adapters.empty()) QSKIP("This environment exposes no network interfaces");
        std::set<AdapterId> identities;
        for (const auto& adapter : snapshot.adapters) {
            QVERIFY(!adapter.id.empty());
            QVERIFY(!adapter.name.empty());
            QVERIFY(identities.insert(adapter.id).second);
            if (adapter.counters) {
                QCOMPARE(adapter.counters->id, adapter.id);
                QVERIFY(adapter.counters->timestamp >= before);
                QVERIFY(adapter.counters->timestamp <= after);
                qInfo().noquote() << QString::fromStdString(adapter.name) << "up=" << adapter.up
                                  << "RX=" << adapter.counters->rx << "TX=" << adapter.counters->tx;
            }
        }
        if (snapshot.primary) QVERIFY(identities.contains(*snapshot.primary));
        const auto next = provider->snapshot();
        QVERIFY2(next.error.empty(), next.error.c_str());
    }
};
QTEST_GUILESS_MAIN(ProviderTests)
#include "ProviderTests.moc"
