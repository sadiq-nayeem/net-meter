#pragma once
#include "INetworkProvider.h"
#include "SamplingEngine.h"
#include <QObject>
#include <QTimer>

Q_DECLARE_METATYPE(netmeter::MonitorUpdate)

namespace netmeter {
class TrafficSampler : public QObject {
    Q_OBJECT
public:
    explicit TrafficSampler(std::unique_ptr<INetworkProvider> provider);
public slots:
    void start();
    void configure(const QString& adapterId, int intervalMs);
    void setPaused(bool paused);
    void resetSession();
signals:
    void updated(const netmeter::MonitorUpdate& update);
private slots:
    void tick();
private:
    std::unique_ptr<INetworkProvider> provider_;
    SamplingEngine engine_;
    QTimer* timer_ = nullptr;
    int intervalMs_ = 1000;
};
} // namespace netmeter
