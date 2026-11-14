#include "SettingsDialog.h"
#include "platform/DesktopIntegration.h"
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace netmeter {
SettingsDialog::SettingsDialog(const AppSettings& settings, const std::vector<NetworkAdapter>& adapters,
                               bool trayAvailable, QWidget* parent)
    : QDialog(parent), original_(settings), downloadColor_(settings.downloadColor), uploadColor_(settings.uploadColor) {
    setWindowTitle("NetMeter settings");
    setMinimumWidth(460);
    auto* layout = new QVBoxLayout(this);
    auto* tabs = new QTabWidget(this);
    layout->addWidget(tabs);
    auto* network = new QWidget(tabs);
    auto* networkForm = new QFormLayout(network);
    adapter_ = new QComboBox(network);
    adapter_->setObjectName("adapterSelector");
    adapter_->setMinimumContentsLength(28);
    adapter_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    adapter_->addItem("Automatic (default route)", QString());
    for (const auto& adapter : adapters)
        adapter_->addItem(QString::fromStdString(adapter.name) + (adapter.up ? " — connected" : " — disconnected"),
                          QString::fromStdString(adapter.id));
    if (!settings.adapterId.isEmpty() && adapter_->findData(settings.adapterId) < 0)
        adapter_->addItem("Unavailable interface (kept selected)", settings.adapterId);
    adapter_->setCurrentIndex(adapter_->findData(settings.adapterId));
    interval_ = new QSpinBox(network);
    interval_->setObjectName("sampleInterval");
    interval_->setRange(500, 2000);
    interval_->setSingleStep(100);
    interval_->setSuffix(" ms");
    interval_->setValue(settings.intervalMs);
    bits_ = new QCheckBox("Show decimal bits per second", network);
    bits_->setChecked(settings.bits);
    networkForm->addRow("Interface", adapter_);
    networkForm->addRow("Sample interval", interval_);
    networkForm->addRow(bits_);
    auto* accounting = new QLabel("Only one interface is counted. Counters include local traffic and may include VPN encapsulation. They are not ISP billing records.", network);
    accounting->setWordWrap(true);
    networkForm->addRow(accounting);
    tabs->addTab(network, "Network");

    auto* appearance = new QWidget(tabs);
    auto* appearanceForm = new QFormLayout(appearance);
    mode_ = new QComboBox(appearance);
    mode_->addItems({"Graph", "Mini", "Vertical"});
    mode_->setCurrentIndex(static_cast<int>(settings.mode));
    theme_ = new QComboBox(appearance);
    theme_->addItems({"System", "Dark", "Light"});
    theme_->setCurrentIndex(static_cast<int>(settings.theme));
    opacity_ = new QDoubleSpinBox(appearance);
    opacity_->setRange(0.3, 1);
    opacity_->setSingleStep(0.05);
    opacity_->setValue(settings.opacity);
    fontScale_ = new QDoubleSpinBox(appearance);
    fontScale_->setRange(0.75, 2);
    fontScale_->setSingleStep(0.1);
    fontScale_->setValue(settings.fontScale);
    fixedScale_ = new QDoubleSpinBox(appearance);
    fixedScale_->setRange(0, 1e15);
    fixedScale_->setDecimals(0);
    fixedScale_->setSuffix(" B/s");
    fixedScale_->setSpecialValueText("Automatic");
    fixedScale_->setValue(settings.fixedScaleBps);
    appearanceForm->addRow("Layout", mode_);
    appearanceForm->addRow("Theme", theme_);
    appearanceForm->addRow("Opacity", opacity_);
    appearanceForm->addRow("Font scale", fontScale_);
    appearanceForm->addRow("Graph ceiling", fixedScale_);
    const auto addColor = [&](const QString& text, QColor* color) {
        auto* button = new QPushButton(color->name(), appearance);
        button->setAccessibleName(text);
        connect(button, &QPushButton::clicked, this, [this, button, color] {
            const auto selected = QColorDialog::getColor(*color, this, "Choose series color");
            if (selected.isValid()) { *color = selected; button->setText(selected.name()); }
        });
        appearanceForm->addRow(text, button);
    };
    addColor("Download color", &downloadColor_);
    addColor("Upload color", &uploadColor_);
    auto* scaleNote = new QLabel("The floating graph shows 60 seconds; Statistics offers longer windows. Values above a fixed ceiling are clipped; numeric readings stay accurate.", appearance);
    scaleNote->setWordWrap(true);
    appearanceForm->addRow(scaleNote);
    tabs->addTab(appearance, "Appearance");

    auto* window = new QWidget(tabs);
    auto* windowForm = new QFormLayout(window);
    const auto checkbox = [&](const QString& text, bool value) {
        auto* control = new QCheckBox(text, window);
        control->setChecked(value);
        windowForm->addRow(control);
        return control;
    };
    topmost_ = checkbox("Always on top", settings.alwaysOnTop);
    locked_ = checkbox("Lock window position", settings.positionLocked);
    clickThrough_ = checkbox("Click-through meter", settings.clickThrough && trayAvailable && supportsClickThrough());
    clickThrough_->setObjectName("clickThroughSetting");
    clickThrough_->setEnabled(trayAvailable && supportsClickThrough());
    clickThrough_->setToolTip(supportsClickThrough()
        ? "Requires a system tray. Turn it off from the tray or Statistics, or launch NetMeter again."
        : "Click-through is currently supported on Windows only.");
    trayOnly_ = checkbox("Tray-only operation (hide taskbar entry)", settings.trayOnly && trayAvailable);
    hideOnClose_ = checkbox("Close button hides to tray", settings.hideOnClose && trayAvailable);
    autostart_ = checkbox("Launch at login", settings.autostart);
    topmost_->setEnabled(!isWayland());
    locked_->setEnabled(!isWayland());
    trayOnly_->setEnabled(trayAvailable);
    hideOnClose_->setEnabled(trayAvailable);
    auto* limitation = new QLabel(isWayland()
        ? "Wayland controls window position and stacking. Exact position restore, position lock and always-on-top are unavailable."
        : "Drag the meter to move it. Resize using its border or bottom-right grip. Right-click for controls; Ctrl+, opens settings.", window);
    limitation->setWordWrap(true);
    windowForm->addRow(limitation);
    if (!trayAvailable) {
        auto* fallback = new QLabel("No system tray is available. The meter remains in the taskbar; closing it exits NetMeter.", window);
        fallback->setWordWrap(true);
        windowForm->addRow(fallback);
    }
    tabs->addTab(window, "Window & startup");
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}
AppSettings SettingsDialog::result() const {
    AppSettings s = original_;
    s.adapterId = adapter_->currentData().toString();
    s.intervalMs = interval_->value();
    s.bits = bits_->isChecked();
    s.mode = static_cast<DisplayMode>(mode_->currentIndex());
    s.theme = static_cast<Theme>(theme_->currentIndex());
    s.opacity = opacity_->value();
    s.fontScale = fontScale_->value();
    s.fixedScaleBps = fixedScale_->value();
    s.downloadColor = downloadColor_;
    s.uploadColor = uploadColor_;
    s.alwaysOnTop = topmost_->isEnabled() && topmost_->isChecked();
    s.positionLocked = locked_->isEnabled() && locked_->isChecked();
    s.clickThrough = clickThrough_->isEnabled() && clickThrough_->isChecked();
    s.trayOnly = trayOnly_->isEnabled() && trayOnly_->isChecked();
    s.hideOnClose = hideOnClose_->isEnabled() && hideOnClose_->isChecked();
    s.autostart = autostart_->isChecked();
    return s;
}
} // namespace netmeter
