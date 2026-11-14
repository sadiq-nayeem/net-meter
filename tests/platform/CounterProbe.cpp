#include "core/INetworkProvider.h"
#include "core/SamplingEngine.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <chrono>
#include <thread>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const auto arguments = app.arguments();
    const int seconds = arguments.size() > 1 ? arguments[1].toInt() : 5;
    if (seconds < 1 || seconds > 60) return 2;
    auto provider = netmeter::makeNetworkProvider();
    netmeter::SamplingEngine engine;
    QTextStream output(stdout);
    auto next = netmeter::Clock::now();
    for (int i = 0; i <= seconds; ++i) {
        std::this_thread::sleep_until(next);
        const auto snapshot = provider->snapshot();
        const auto update = engine.process(snapshot, netmeter::Clock::now());
        QJsonArray adapters;
        for (const auto& adapter : snapshot.adapters) {
            if (!adapter.counters) continue;
            adapters.append(QJsonObject{{"id", QString::fromStdString(adapter.id)},
                {"name", QString::fromStdString(adapter.name)}, {"up", adapter.up},
                {"rx", QString::number(adapter.counters->rx)}, {"tx", QString::number(adapter.counters->tx)}});
        }
        const QJsonObject row{{"second", i}, {"adapters", adapters},
            {"selected", QString::fromStdString(update.sample.adapterId)},
            {"downloadBps", update.sample.downloadBps}, {"uploadBps", update.sample.uploadBps},
            {"valid", update.sample.valid()}, {"error", QString::fromStdString(snapshot.error)}};
        output << QJsonDocument(row).toJson(QJsonDocument::Compact) << '\n';
        output.flush();
        if (!snapshot.error.empty()) return 1;
        next += std::chrono::seconds(1);
    }
    return 0;
}
