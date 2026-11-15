#include "Settings.h"
#include <algorithm>
#include <cmath>

namespace netmeter {
namespace {
double bounded(const QVariant& value, double fallback, double low, double high) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number) ? std::clamp(number, low, high) : fallback;
}
} // namespace
AppSettings AppSettings::load(QSettings& settings) {
    AppSettings s;
    settings.beginGroup("v1");
    s.adapterId = settings.value("network/adapterId").toString();
    s.intervalMs = settings.value("network/intervalMs", 1000).toInt();
    s.intervalMs = std::clamp(s.intervalMs, 500, 2000);
    s.bits = settings.value("appearance/bits", false).toBool();
    s.mode = static_cast<DisplayMode>(std::clamp(settings.value("appearance/mode", 0).toInt(), 0, 2));
    s.theme = static_cast<Theme>(std::clamp(settings.value("appearance/theme", 0).toInt(), 0, 2));
    const QColor download(settings.value("appearance/downloadColor", s.downloadColor.name()).toString());
    const QColor upload(settings.value("appearance/uploadColor", s.uploadColor.name()).toString());
    if (download.isValid()) s.downloadColor = download;
    if (upload.isValid()) s.uploadColor = upload;
    s.opacity = bounded(settings.value("appearance/opacity", s.opacity), s.opacity, 0.3, 1);
    s.fontScale = bounded(settings.value("appearance/fontScale", s.fontScale), s.fontScale, 0.75, 2);
    s.fixedScaleBps = bounded(settings.value("graph/fixedScaleBps", 0), 0, 0, 1e15);
    s.alwaysOnTop = settings.value("window/alwaysOnTop", false).toBool();
    s.positionLocked = settings.value("window/positionLocked", false).toBool();
    s.clickThrough = settings.value("window/clickThrough", false).toBool();
    s.statisticsGeometry = settings.value("statistics/geometry").toByteArray();
    s.statisticsSize = settings.value("statistics/size", s.statisticsSize).toSize().boundedTo(QSize(4096, 2160)).expandedTo(QSize(760, 420));
    s.trayOnly = settings.value("window/trayOnly", false).toBool();
    s.hideOnClose = settings.value("window/hideOnClose", true).toBool();
    s.autostart = settings.value("startup/enabled", false).toBool();
    s.historyEnabled = settings.value("history/enabled", true).toBool();
    s.historyRetentionDays = std::clamp(settings.value("history/retentionDays", 365).toInt(), 30, 1095);
    s.geometry = settings.value("window/geometry").toRect();
    for (int i = 0; i < 3; ++i) {
        const auto size = settings.value(QString("window/size%1").arg(i), s.sizes[i]).toSize();
        if (size.isValid()) s.sizes[i] = size.boundedTo(QSize(4096, 2160)).expandedTo(QSize(150, 40));
    }
    settings.endGroup();
    return s;
}
void AppSettings::save(QSettings& settings) const {
    settings.beginGroup("v1");
    settings.setValue("schemaVersion", 1);
    settings.setValue("network/adapterId", adapterId);
    settings.setValue("network/intervalMs", intervalMs);
    settings.setValue("appearance/bits", bits);
    settings.setValue("appearance/mode", static_cast<int>(mode));
    settings.setValue("appearance/theme", static_cast<int>(theme));
    settings.setValue("appearance/downloadColor", downloadColor.name());
    settings.setValue("appearance/uploadColor", uploadColor.name());
    settings.setValue("appearance/opacity", opacity);
    settings.setValue("appearance/fontScale", fontScale);
    settings.setValue("graph/fixedScaleBps", fixedScaleBps);
    settings.setValue("window/alwaysOnTop", alwaysOnTop);
    settings.setValue("window/positionLocked", positionLocked);
    settings.setValue("window/clickThrough", clickThrough);
    settings.setValue("statistics/geometry", statisticsGeometry);
    settings.setValue("statistics/size", statisticsSize);
    settings.setValue("window/trayOnly", trayOnly);
    settings.setValue("window/hideOnClose", hideOnClose);
    settings.setValue("window/geometry", geometry);
    settings.setValue("startup/enabled", autostart);
    settings.setValue("history/enabled", historyEnabled);
    settings.setValue("history/retentionDays", historyRetentionDays);
    for (int i = 0; i < 3; ++i)
        settings.setValue(QString("window/size%1").arg(i), sizes[i]);
    settings.endGroup();
    settings.sync();
}
} // namespace netmeter
