#include "TrayController.h"
#include "core/UnitFormatter.h"
#include "platform/DesktopIntegration.h"
#include <QActionGroup>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSystemTrayIcon>
#include <QWidget>

namespace netmeter {
void TrayController::notify(const QString& title, const QString& message) {
    if (available_ && QSystemTrayIcon::supportsMessages()) tray_->showMessage(title,message,QSystemTrayIcon::Information,10000);
}
QIcon TrayController::applicationIcon() {
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#202833"));
    painter.drawRoundedRect(QRectF(1, 1, 62, 62), 14, 14);
    painter.setPen(QPen(QColor("#55B6F7"), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(19, 14, 19, 47);
    painter.drawLine(10, 37, 19, 47);
    painter.drawLine(19, 47, 28, 37);
    painter.setPen(QPen(QColor("#66D6A3"), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(45, 50, 45, 17);
    painter.drawLine(36, 27, 45, 17);
    painter.drawLine(45, 17, 54, 27);
    painter.end();
    return QIcon(image);
}
TrayController::TrayController(QWidget* menuParent) : QObject(menuParent), available_(QSystemTrayIcon::isSystemTrayAvailable()) {
    // A transparent meter must never make its recovery menu input-transparent.
    menu_ = new QMenu;
    visibility_ = menu_->addAction("Hide meter", this, &TrayController::toggleVisibleRequested);
    auto* layoutMenu = menu_->addMenu("Display mode");
    auto* modes = new QActionGroup(this);
    for (int i = 0; i < 3; ++i) {
        auto* action = layoutMenu->addAction(QStringList{"Graph", "Mini", "Vertical"}[i]);
        action->setCheckable(true);
        modes->addAction(action);
        modes_.append(action);
        connect(action, &QAction::triggered, this, [this, i] { emit modeRequested(static_cast<DisplayMode>(i)); });
    }
    menu_->addAction("Settings…", this, &TrayController::settingsRequested);
    adaptersMenu_ = menu_->addMenu("Network interface");
    connect(adaptersMenu_, &QMenu::aboutToShow, this, &TrayController::rebuildAdapters);
    pause_ = menu_->addAction("Pause monitoring");
    pause_->setCheckable(true);
    connect(pause_, &QAction::triggered, this, &TrayController::pauseRequested);
    topmost_ = menu_->addAction(isWayland() ? "Always on top (unavailable on Wayland)" : "Always on top");
    topmost_->setCheckable(true);
    topmost_->setEnabled(!isWayland());
    connect(topmost_, &QAction::triggered, this, &TrayController::topmostRequested);
    clickThrough_ = menu_->addAction("Click-through meter");
    clickThrough_->setCheckable(true);
    clickThrough_->setEnabled(available_ && supportsClickThrough());
    clickThrough_->setToolTip("Pass clicks to windows below. Turn this off here to interact with the meter.");
    connect(clickThrough_, &QAction::triggered, this, &TrayController::clickThroughRequested);
    menu_->addAction("Statistics…", this, &TrayController::statisticsRequested);
    menu_->addSeparator();
    menu_->addAction("Exit NetMeter", this, &TrayController::exitRequested);
    tray_ = new QSystemTrayIcon(applicationIcon(), this);
    tray_->setToolTip("NetMeter");
    tray_->setContextMenu(menu_);
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) emit toggleVisibleRequested();
    });
    tray_->show();
}
TrayController::~TrayController() {
    tray_->hide();
    tray_->setContextMenu(nullptr);
    delete menu_;
}
void TrayController::refresh(const AppSettings& settings, const MonitorUpdate& update, bool visible, bool paused) {
    settings_ = settings;
    latest_ = update;
    const bool available = QSystemTrayIcon::isSystemTrayAvailable();
    if (available != available_) {
        available_ = available;
        emit availabilityChanged(available);
    }
    visibility_->setText(visible ? "Hide meter" : "Show meter");
    visibility_->setEnabled(available_);
    pause_->setChecked(paused);
    pause_->setText(paused ? "Resume monitoring" : "Pause monitoring");
    topmost_->setChecked(settings.alwaysOnTop && !isWayland());
    clickThrough_->setEnabled(available_ && supportsClickThrough());
    clickThrough_->setChecked(settings.clickThrough && available_ && supportsClickThrough());
    for (int i = 0; i < modes_.size(); ++i) modes_[i]->setChecked(i == static_cast<int>(settings.mode));
    tray_->setToolTip("NetMeter\n" + (update.sample.valid()
        ? "↓ " + formatRate(update.sample.downloadBps, settings.bits) + "   ↑ " + formatRate(update.sample.uploadBps, settings.bits)
        : sampleStateText(update.sample.state)) + (historyWarning_.isEmpty() ? QString() : "\nHistory: " + historyWarning_));
}
void TrayController::rebuildAdapters() {
    adaptersMenu_->clear();
    const auto add = [&](const QString& text, const QString& id) {
        auto* action = adaptersMenu_->addAction(text);
        action->setCheckable(true);
        action->setChecked(settings_.adapterId == id);
        connect(action, &QAction::triggered, this, [this, id] { emit adapterRequested(id); });
    };
    add("Automatic (default route)", {});
    bool found = settings_.adapterId.isEmpty();
    for (const auto& adapter : latest_.adapters) {
        const auto id = QString::fromStdString(adapter.id);
        const auto name = QString::fromStdString(adapter.name);
        add(name.left(70).replace('&', "&&") + (adapter.up ? " — connected" : " — disconnected"), id);
        found = found || id == settings_.adapterId;
    }
    if (!found) add("Unavailable interface (kept selected)", settings_.adapterId);
}
} // namespace netmeter
