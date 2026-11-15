#pragma once
#include "core/NetworkTypes.h"
#include "storage/Settings.h"
#include <QIcon>
#include <QObject>

class QAction;
class QMenu;
class QSystemTrayIcon;
class QWidget;
namespace netmeter {
class TrayController : public QObject {
    Q_OBJECT
public:
    explicit TrayController(QWidget* menuParent);
    ~TrayController() override;
    bool available() const { return available_; }
    QMenu* menu() const { return menu_; }
    void refresh(const AppSettings& settings, const MonitorUpdate& update, bool visible, bool paused);
    static QIcon applicationIcon();
    void setHistoryWarning(QString warning) { historyWarning_ = std::move(warning); }
    void notify(const QString& title, const QString& message);
signals:
    void toggleVisibleRequested();
    void modeRequested(netmeter::DisplayMode mode);
    void settingsRequested();
    void adapterRequested(const QString& id);
    void pauseRequested(bool paused);
    void topmostRequested(bool topmost);
    void clickThroughRequested(bool enabled);
    void statisticsRequested();
    void exitRequested();
    void availabilityChanged(bool available);
private:
    void rebuildAdapters();
    QMenu* menu_;
    QMenu* adaptersMenu_;
    QSystemTrayIcon* tray_;
    QAction* visibility_;
    QAction* pause_;
    QAction* topmost_;
    QAction* clickThrough_;
    QList<QAction*> modes_;
    AppSettings settings_;
    MonitorUpdate latest_;
    QString historyWarning_;
    bool available_;
};
} // namespace netmeter
