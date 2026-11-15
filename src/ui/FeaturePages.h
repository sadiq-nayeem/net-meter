#pragma once
#include "core/NetworkTypes.h"
#include <QObject>
#include <memory>
class QSettings;
namespace netmeter {
class StatisticsWindow; class HistoryService; class TrayController;
class FeaturePages : public QObject {
    Q_OBJECT
public:
    FeaturePages(StatisticsWindow& window, HistoryService& history, HistoryService& appsHistory,
                 QSettings& settings, TrayController& tray);
    ~FeaturePages() override;
    void receive(const MonitorUpdate& update);
    void setPaused(bool paused);
    void stop();
private:
    struct State;
    std::unique_ptr<State> state_;
};
}
