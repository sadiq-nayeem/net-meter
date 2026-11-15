#pragma once
#include "core/NetworkTypes.h"
#include "storage/Settings.h"
#include <QWidget>

class QLabel;
class QMenu;
class QBoxLayout;
class QToolButton;
class QSizeGrip;
namespace netmeter {
class TrafficGraph;
class MeterWindow : public QWidget {
    Q_OBJECT
public:
    explicit MeterWindow(QWidget* parent = nullptr);
    void applySettings(const AppSettings& settings, bool trayAvailable);
    void receive(const MonitorUpdate& update);
    void setHistoryWarning(QString warning);
    void setControlMenu(QMenu* menu);
    void restoreVisibleGeometry(const QRect& geometry);
    void ensureVisibleOnScreen();
    void activateMeter();
    DisplayMode displayMode() const { return settings_.mode; }
    bool clickThroughActive() const { return windowFlags().testFlag(Qt::WindowTransparentForInput); }
    static QRect visibleGeometry(QRect desired, const QList<QRect>& screens);
signals:
    void settingsRequested();
    void closeRequested();
protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
private:
    void refreshReadouts();
    AppSettings settings_;
    MonitorUpdate latest_;
    QString historyWarning_;
    QLabel* download_;
    QLabel* upload_;
    QLabel* status_;
    QWidget* header_;
    QToolButton* menuButton_;
    TrafficGraph* graph_;
    QBoxLayout* rates_;
    QSizeGrip* grip_;
    QMenu* menu_ = nullptr;
    bool fallbackMoving_ = false;
    QPoint dragOffset_;
};
} // namespace netmeter
