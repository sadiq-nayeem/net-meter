#pragma once
#include "core/NetworkTypes.h"
#include <QObject>
#include <memory>
#include <functional>
#include <optional>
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
    void initialize();
protected:
    bool eventFilter(QObject* watched,QEvent* event) override;
private:
    struct State;
    std::unique_ptr<State> state_;
    std::function<std::unique_ptr<State>()> factory_;
    std::optional<MonitorUpdate> latest_;
    bool paused_ = false;
};
}
