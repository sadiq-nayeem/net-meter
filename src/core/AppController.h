#pragma once
#include "AppAccounting.h"
#include <QObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
namespace netmeter {
class AppController : public QObject {
    Q_OBJECT
public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;
    void start();
    void stop();
    void configure(QString id, quint32 index, bool paused);
    const AppAccounting& accounting() const { return accounting_; }
    QString status() const { return status_; }
    bool active() const { return active_; }
    void resetSession();
signals:
    void changed();
    void accepted(const netmeter::AppFrame& frame);
private:
    void launch(bool elevated);
    void sendConfiguration();
    void read();
    void fail(QString message);
    AppAccounting accounting_;
    QLocalServer server_;
    QLocalSocket* socket_ = nullptr;
    QTimer timeout_, stale_;
    QString secret_, interface_, status_ = "Per-app collection is off. Saved app history remains available.";
    quint32 index_ = 0;
    qint64 helperPid_ = 0;
    int revision_ = 0;
    bool paused_ = true, active_ = false, authenticated_ = false, elevated_ = false, restarting_ = false;
    TimePoint lastFrame_{};
};
}
