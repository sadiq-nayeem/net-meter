#include "MeterWindow.h"
#include "TrafficGraph.h"
#include "core/UnitFormatter.h"
#include "platform/DesktopIntegration.h"
#include <QApplication>
#include <QBoxLayout>
#include <QCloseEvent>
#include <QContextMenuEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QScreen>
#include <QSizeGrip>
#include <QToolButton>
#include <QWindow>
#include <algorithm>

namespace netmeter {
MeterWindow::MeterWindow(QWidget* parent) : QWidget(parent) {
    setObjectName("meter");
    setWindowTitle("NetMeter");
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 7, 12, 9);
    root->setSpacing(5);
    header_ = new QWidget(this);
    auto* headerLayout = new QHBoxLayout(header_);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    auto* title = new QLabel("NetMeter", header_);
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    title->setObjectName("title");
    menuButton_ = new QToolButton(header_);
    // Use the ordinary ellipsis supported by system UI fonts. U+22EF (a math
    // symbol) triggers an expensive fallback-font search on Windows/Segoe UI.
    menuButton_->setText("…");
    menuButton_->setToolTip("Meter controls (right-click anywhere)");
    menuButton_->setAccessibleName("Meter controls");
    menuButton_->setAutoRaise(true);
    menuButton_->setFixedSize(26, 22);
    headerLayout->addWidget(title);
    headerLayout->addStretch();
    headerLayout->addWidget(menuButton_);
    // Header blank space should behave like the frameless window's title bar.
    header_->setAttribute(Qt::WA_TransparentForMouseEvents, false);
    root->addWidget(header_);
    rates_ = new QBoxLayout(QBoxLayout::LeftToRight);
    rates_->setSpacing(16);
    download_ = new QLabel("↓ —", this);
    upload_ = new QLabel("↑ —", this);
    download_->setObjectName("downloadRate");
    upload_->setObjectName("uploadRate");
    download_->setAccessibleName("Download speed");
    upload_->setAccessibleName("Upload speed");
    for (auto* label : {download_, upload_}) {
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        rates_->addWidget(label);
    }
    root->addLayout(rates_);
    graph_ = new TrafficGraph(this);
    graph_->setObjectName("trafficGraph");
    root->addWidget(graph_, 1);
    status_ = new QLabel(this);
    status_->setObjectName("connectionStatus");
    status_->setAttribute(Qt::WA_TransparentForMouseEvents);
    root->addWidget(status_);
    grip_ = new QSizeGrip(this);
    grip_->setFixedSize(13, 13);
    grip_->setToolTip("Resize meter");
    connect(menuButton_, &QToolButton::clicked, this, [this] {
        if (menu_) menu_->popup(menuButton_->mapToGlobal(QPoint(0, menuButton_->height())));
    });
    connect(qApp, &QGuiApplication::screenRemoved, this, [this] { ensureVisibleOnScreen(); });
    const auto watchScreen = [this](QScreen* screen) {
        connect(screen, &QScreen::availableGeometryChanged, this, [this] { ensureVisibleOnScreen(); });
    };
    for (auto* screen : QGuiApplication::screens()) watchScreen(screen);
    connect(qApp, &QGuiApplication::screenAdded, this, watchScreen);
}
void MeterWindow::setControlMenu(QMenu* menu) { menu_ = menu; }
void MeterWindow::applySettings(const AppSettings& settings, bool trayAvailable) {
    const bool wasVisible = isVisible();
    settings_ = settings;
    auto flags = Qt::FramelessWindowHint | (settings.trayOnly && trayAvailable ? Qt::Tool : Qt::Window);
    if (settings.alwaysOnTop && !isWayland()) flags |= Qt::WindowStaysOnTopHint;
    if (settings.clickThrough && trayAvailable && supportsClickThrough())
        flags |= Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus;
    if (windowFlags() != flags) setWindowFlags(flags);
    setWindowOpacity(settings.opacity);
    const bool graphMode = settings.mode == DisplayMode::Graph;
    header_->setVisible(graphMode);
    graph_->setVisible(graphMode);
    status_->setVisible(graphMode);
    rates_->setDirection(settings.mode == DisplayMode::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    rates_->setSpacing(settings.mode == DisplayMode::Vertical ? 3 : 16);
    QFont base = QApplication::font();
    base.setPointSizeF(std::max(8.0, base.pointSizeF()) * settings.fontScale);
    setFont(base);
    auto numberFont = base;
    numberFont.setPointSizeF(base.pointSizeF() * 1.2);
    numberFont.setWeight(QFont::DemiBold);
    download_->setFont(numberFont);
    upload_->setFont(numberFont);
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const QString background = dark ? "#202833" : "#F4F7FA";
    const QString foreground = dark ? "#EEF3F8" : "#1D2A38";
    const QString muted = dark ? "#9BAABB" : "#526479";
    const auto downloadColor = dark ? settings.downloadColor : settings.downloadColor.darker(170);
    const auto uploadColor = dark ? settings.uploadColor : settings.uploadColor.darker(170);
    setStyleSheet(QString("QWidget#meter { background: %1; color: %2; border: 1px solid %3; }"
                          "QLabel { background: transparent; border: none; }"
                          "QLabel#title, QLabel#connectionStatus { color: %3; }"
                          "QLabel#downloadRate { color: %4; } QLabel#uploadRate { color: %5; }"
                          "QToolButton { color: %2; border: none; border-radius: 4px; }"
                          "QToolButton:hover { background: %3; color: %1; }")
                      .arg(background, foreground, muted, downloadColor.name(), uploadColor.name()));
    graph_->setAppearance(downloadColor, uploadColor, QColor(muted), settings.bits,
                          settings.fixedScaleBps, settings.intervalMs);
    setMinimumSize(graphMode ? QSize(300, 195) : (settings.mode == DisplayMode::Mini ? QSize(300, 48) : QSize(205, 85)));
    layout()->activate();
    resize(settings.sizes[static_cast<int>(settings.mode)].expandedTo(minimumSizeHint()));
    refreshReadouts();
    if (wasVisible) show();
    ensureVisibleOnScreen();
}
void MeterWindow::receive(const MonitorUpdate& update) {
    if (update.sample.adapterId != latest_.sample.adapterId)
        graph_->clear();
    latest_ = update;
    graph_->append(update.sample);
    refreshReadouts();
}
void MeterWindow::setHistoryWarning(QString warning) { historyWarning_ = std::move(warning); refreshReadouts(); }
void MeterWindow::refreshReadouts() {
    const auto& sample = latest_.sample;
    download_->setText("↓ " + (sample.valid() ? formatRate(sample.downloadBps, settings_.bits) : QStringLiteral("—")));
    upload_->setText("↑ " + (sample.valid() ? formatRate(sample.uploadBps, settings_.bits) : QStringLiteral("—")));
    const auto state = sampleStateText(sample.state);
    const auto adapter = QString::fromStdString(latest_.adapterName);
    const auto caption = (historyWarning_.isEmpty() ? QString() : QStringLiteral("History needs attention · "))
        + (adapter.isEmpty() ? state : adapter + " · " + state)
        + (clickThroughActive() ? QStringLiteral(" · Click-through") : QString());
    status_->setText(status_->fontMetrics().elidedText(caption, Qt::ElideRight, std::max(0, width() - 28)));
    setToolTip(caption + (latest_.error.empty() ? QString() : "\n" + QString::fromStdString(latest_.error))
               + (historyWarning_.isEmpty() ? QString() : "\n" + historyWarning_));
}
QRect MeterWindow::visibleGeometry(QRect desired, const QList<QRect>& screens) {
    if (screens.empty()) return desired;
    QRect screen = screens.front();
    int largestIntersection = 0;
    for (const auto& candidate : screens) {
        const auto intersection = candidate.intersected(desired);
        const int area = std::max(0, intersection.width()) * std::max(0, intersection.height());
        if (area > largestIntersection) {
            largestIntersection = area;
            screen = candidate;
        }
    }
    const QSize size = desired.size().expandedTo(QSize(150, 40)).boundedTo(screen.size());
    int x = screen.x() + 24;
    int y = screen.y() + 24;
    if (largestIntersection > 0) { x = desired.x(); y = desired.y(); }
    x = std::clamp(x, screen.left(), screen.right() - size.width() + 1);
    y = std::clamp(y, screen.top(), screen.bottom() - size.height() + 1);
    return QRect(QPoint(x, y), size);
}
void MeterWindow::restoreVisibleGeometry(const QRect& geometry) {
    if (geometry.isValid() && !isWayland()) {
        QList<QRect> screens;
        for (auto* screen : QGuiApplication::screens()) screens.append(screen->availableGeometry());
        const auto safe = visibleGeometry(QRect(geometry.topLeft(), size()), screens);
        setGeometry(safe);
    }
    ensureVisibleOnScreen();
}
void MeterWindow::ensureVisibleOnScreen() {
    if (isWayland()) return;
    QList<QRect> screens;
    for (auto* screen : QGuiApplication::screens()) screens.append(screen->availableGeometry());
    const auto safe = visibleGeometry(geometry(), screens);
    if (safe != geometry()) setGeometry(safe);
}
void MeterWindow::activateMeter() {
    showNormal();
    ensureVisibleOnScreen();
    raise();
    activateWindow();
}
void MeterWindow::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return QWidget::mousePressEvent(event);
    const auto point = event->position();
    Qt::Edges edges;
    if (point.x() < 6) edges |= Qt::LeftEdge;
    if (point.x() > width() - 6) edges |= Qt::RightEdge;
    if (point.y() < 6) edges |= Qt::TopEdge;
    if (point.y() > height() - 6) edges |= Qt::BottomEdge;
    if (edges && windowHandle() && windowHandle()->startSystemResize(edges)) return;
    if (!settings_.positionLocked) {
        if (windowHandle() && windowHandle()->startSystemMove()) return;
        if (!isWayland()) {
            fallbackMoving_ = true;
            dragOffset_ = event->globalPosition().toPoint() - frameGeometry().topLeft();
        }
    }
}
void MeterWindow::mouseMoveEvent(QMouseEvent* event) {
    if (fallbackMoving_ && (event->buttons() & Qt::LeftButton))
        move(event->globalPosition().toPoint() - dragOffset_);
}
void MeterWindow::mouseReleaseEvent(QMouseEvent*) {
    fallbackMoving_ = false;
    ensureVisibleOnScreen();
}
void MeterWindow::contextMenuEvent(QContextMenuEvent* event) {
    if (menu_) menu_->popup(event->globalPos());
}
void MeterWindow::closeEvent(QCloseEvent* event) {
    // close() hides this reusable widget; ignoring the event stops Qt's explicit
    // quit sequence before it can close an independent Statistics window.
    event->accept();
    emit closeRequested();
}
void MeterWindow::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    grip_->move(width() - grip_->width() - 1, height() - grip_->height() - 1);
    grip_->raise();
    refreshReadouts();
}
void MeterWindow::keyPressEvent(QKeyEvent* event) {
    if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_Comma)
        emit settingsRequested();
    else if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_Q)
        QCoreApplication::quit();
    else
        QWidget::keyPressEvent(event);
}
} // namespace netmeter
