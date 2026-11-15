#include "core/TrafficSampler.h"
#include "platform/AppCollectorBackend.h"
#include <cstring>
#include "platform/DesktopIntegration.h"
#include "storage/Settings.h"
#include "storage/HistoryService.h"
#include "ui/HistoryPage.h"
#include "ui/FeaturePages.h"
#include "ui/MeterWindow.h"
#include "ui/StatisticsWindow.h"
#include "ui/SettingsDialog.h"
#include "ui/SingleInstance.h"
#include "ui/TrayController.h"
#include "ui/Theme.h"
#include <QDebug>
#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleHints>
#include <QThread>
#include <QTimer>
#include <functional>
#include <algorithm>

int main(int argc, char* argv[]) {
    if (argc > 1 && std::strcmp(argv[1], "--app-collector") == 0) return netmeter::runAppCollector(argc, argv);
    QApplication app(argc, argv);
    app.setApplicationName("NetMeter");
    app.setOrganizationName("NetMeter");
    app.setApplicationVersion("0.3.0");
    app.setWindowIcon(netmeter::TrayController::applicationIcon());
    app.setQuitOnLastWindowClosed(false);
    QCommandLineParser parser;
    parser.setApplicationDescription("Lightweight live network bandwidth meter");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"smoke-test", "Exit automatically after a short real-provider startup check."});
    parser.addOption({"data-dir", "Use this directory for portable preferences and instance state.", "directory"});
    parser.addOption({"screenshot", "Save the actual meter after warmup, then exit (validation only).", "file"});
    parser.addOption({"capture-delay", "Delay before a validation capture, in milliseconds.", "milliseconds", "3500"});
    parser.addOption({"capture-view", "Validation view: meter, settings, statistics, interfaces, activity, history, history-monthly, applications, reports, quota, alerts or stopwatch.", "view", "meter"});
    parser.process(app);
    const bool captureRequested = parser.isSet("screenshot");
    if (captureRequested) qInfo("Validation: application initialized");

    const auto dataDirectory = parser.value("data-dir");
    if (!dataDirectory.isEmpty()) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dataDirectory);
    }
    netmeter::SingleInstance instance(dataDirectory.isEmpty() ? QString() : dataDirectory + "/runtime");
    const auto ownership = instance.acquire();
    if (ownership == netmeter::SingleInstance::Result::ActivatedExisting) return 0;
    if (ownership == netmeter::SingleInstance::Result::Error) {
        QMessageBox::critical(nullptr, "NetMeter", instance.error());
        return 1;
    }
    QSettings persistent;
    auto settings = netmeter::AppSettings::load(persistent);
    settings.autostart = netmeter::autostartEnabled();
    if (netmeter::isWayland()) { settings.alwaysOnTop = false; settings.positionLocked = false; }
    const auto systemPalette = app.palette();
    netmeter::applyApplicationTheme(settings.theme, systemPalette);
    netmeter::MeterWindow meter;
    netmeter::TrayController tray(&meter);
    if (!tray.available() || !netmeter::supportsClickThrough()) settings.clickThrough = false;
    netmeter::StatisticsWindow statistics;
    statistics.applyPreferences(settings, false, tray.available());
    statistics.restoreWindowGeometry(settings.statisticsGeometry, settings.statisticsSize);
    meter.setControlMenu(tray.menu());
    meter.applySettings(settings, tray.available());
    meter.restoreVisibleGeometry(settings.geometry);
    meter.show();

    qRegisterMetaType<netmeter::MonitorUpdate>();
    QThread samplingThread;
    samplingThread.setObjectName("network-sampler");
    auto* sampler = new netmeter::TrafficSampler(netmeter::makeNetworkProvider());
    sampler->configure(settings.adapterId, settings.intervalMs);
    sampler->moveToThread(&samplingThread);
    QObject::connect(&samplingThread, &QThread::started, sampler, &netmeter::TrafficSampler::start);
    QObject::connect(&samplingThread, &QThread::finished, sampler, &QObject::deleteLater);
    netmeter::MonitorUpdate latest;
    bool paused = false;
    const auto rememberGeometry = [&] {
        settings.geometry = meter.geometry();
        settings.sizes[static_cast<int>(settings.mode)] = meter.size();
    };
    const auto refreshTray = [&] { tray.refresh(settings, latest, meter.isVisible(), paused); };
    const auto historyDirectory = dataDirectory.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) : dataDirectory;
    netmeter::HistoryService history(historyDirectory + "/history.sqlite", settings.historyEnabled, settings.historyRetentionDays);
    netmeter::HistoryService appsHistory(historyDirectory + "/app-usage.sqlite", settings.historyEnabled, settings.historyRetentionDays);
    netmeter::FeaturePages features(statistics,history,appsHistory,persistent,tray);
    QObject::connect(statistics.historyPage(), &netmeter::HistoryPage::queryRequested, &history, &netmeter::HistoryService::request);
    QObject::connect(&history, &netmeter::HistoryService::resultReady, statistics.historyPage(), &netmeter::HistoryPage::receive);
    QObject::connect(statistics.historyPage(), &netmeter::HistoryPage::clearRequested, &history, &netmeter::HistoryService::clear);
    QObject::connect(&history, &netmeter::HistoryService::statusChanged, &app, [&](const netmeter::HistoryStatus& status) {
        auto warning = status.error;
        if (status.dropped) warning += QString(" %1 intervals could not be saved.").arg(status.dropped);
        meter.setHistoryWarning(warning); tray.setHistoryWarning(warning);
        statistics.historyPage()->setStatus(status); refreshTray();
    });
    QObject::connect(statistics.historyPage(), &netmeter::HistoryPage::preferencesRequested, &app, [&](bool enabled, int days) {
        settings.historyEnabled = enabled; settings.historyRetentionDays = days;
        history.configure(enabled, days); appsHistory.configure(enabled, days); settings.save(persistent);
        statistics.historyPage()->reload();
        if (persistent.status() != QSettings::NoError)
            QMessageBox::warning(&statistics, "History preferences", "Could not save history preferences. Check that your settings location is writable.");
    });
    const auto apply = [&] {
        if (!tray.available() || !netmeter::supportsClickThrough()) settings.clickThrough = false;
        netmeter::applyApplicationTheme(settings.theme, systemPalette);
        meter.applySettings(settings, tray.available());
        statistics.applyPreferences(settings, paused, tray.available());
        QMetaObject::invokeMethod(sampler, [sampler, id = settings.adapterId, interval = settings.intervalMs] {
            sampler->configure(id, interval);
        }, Qt::QueuedConnection);
        settings.save(persistent);
        if (persistent.status() != QSettings::NoError)
            QMessageBox::warning(&meter, "Preferences", "Could not save preferences. Check that your settings location is writable.");
        refreshTray();
    };
    const auto openSettings = [&] {
        rememberGeometry();
        netmeter::SettingsDialog dialog(settings, latest.adapters, tray.available(), statistics.isVisible() ? static_cast<QWidget*>(&statistics) : nullptr);
        if (dialog.exec() != QDialog::Accepted) return;
        auto next = dialog.result();
        if (next.autostart != settings.autostart) {
            const auto error = netmeter::setAutostartEnabled(next.autostart);
            if (!error.isEmpty()) {
                QMessageBox::warning(&meter, "Login startup", error);
                next.autostart = netmeter::autostartEnabled();
            }
        }
        settings = next;
        apply();
    };
    const auto hideOrQuit = [&] {
        if (settings.hideOnClose && tray.available()) {
            meter.hide();
            refreshTray();
        } else app.quit();
    };
    QObject::connect(&meter, &netmeter::MeterWindow::settingsRequested, &app, openSettings);
    QObject::connect(&meter, &netmeter::MeterWindow::closeRequested, &app, hideOrQuit);
    QObject::connect(&tray, &netmeter::TrayController::settingsRequested, &app, openSettings);
    QObject::connect(&tray, &netmeter::TrayController::exitRequested, &app, &QApplication::quit);
    QObject::connect(&tray, &netmeter::TrayController::toggleVisibleRequested, &app, [&] {
        if (meter.isVisible() && tray.available()) meter.hide();
        else meter.activateMeter();
        refreshTray();
    });
    QObject::connect(&tray, &netmeter::TrayController::modeRequested, &app, [&](netmeter::DisplayMode mode) {
        rememberGeometry(); settings.mode = mode; apply();
    });
    const auto selectAdapter = [&](const QString& id) {
        rememberGeometry(); settings.adapterId = id; apply();
    };
    QObject::connect(&tray, &netmeter::TrayController::adapterRequested, &app, selectAdapter);
    QObject::connect(&statistics, &netmeter::StatisticsWindow::adapterRequested, &app, selectAdapter);
    QObject::connect(&tray, &netmeter::TrayController::topmostRequested, &app, [&](bool topmost) {
        rememberGeometry(); settings.alwaysOnTop = topmost; apply();
    });
    const auto setPaused = [&](bool value) {
        paused = value;
        features.setPaused(value);
        QMetaObject::invokeMethod(sampler, [sampler, value] { sampler->setPaused(value); }, Qt::QueuedConnection);
        statistics.applyPreferences(settings, paused, tray.available());
        refreshTray();
    };
    QObject::connect(&tray, &netmeter::TrayController::pauseRequested, &app, setPaused);
    QObject::connect(&statistics, &netmeter::StatisticsWindow::pauseRequested, &app, setPaused);
    const auto setClickThrough = [&](bool enabled) {
        rememberGeometry(); settings.clickThrough = enabled; apply();
    };
    QObject::connect(&tray, &netmeter::TrayController::clickThroughRequested, &app, setClickThrough);
    QObject::connect(&statistics, &netmeter::StatisticsWindow::clickThroughRequested, &app, setClickThrough);
    const auto showInteractiveMeter = [&] {
        if (settings.clickThrough) { rememberGeometry(); settings.clickThrough = false; apply(); }
        meter.activateMeter();
    };
    QObject::connect(&statistics, &netmeter::StatisticsWindow::showMeterRequested, &app, showInteractiveMeter);
    QObject::connect(&statistics, &netmeter::StatisticsWindow::settingsRequested, &app, openSettings);
    QObject::connect(&statistics, &netmeter::StatisticsWindow::exitRequested, &app, &QApplication::quit);
    QObject::connect(&statistics, &netmeter::StatisticsWindow::unitsRequested, &app, [&](bool bits) {
        rememberGeometry(); settings.bits = bits; apply();
    });
    QObject::connect(&tray, &netmeter::TrayController::statisticsRequested, &app, [&] {
        statistics.show(); statistics.raise(); statistics.activateWindow();
    });
    QObject::connect(&statistics, &netmeter::StatisticsWindow::resetRequested, sampler, &netmeter::TrafficSampler::resetSession);
    QObject::connect(&tray, &netmeter::TrayController::availabilityChanged, &app, [&](bool available) {
        rememberGeometry();
        if (!available) settings.clickThrough = false;
        meter.applySettings(settings, available);
        statistics.applyPreferences(settings, paused, available);
        settings.save(persistent);
        if (!available) meter.activateMeter();
    });
    QObject::connect(&instance, &netmeter::SingleInstance::activationRequested, &app, showInteractiveMeter);
    QObject::connect(sampler, &netmeter::TrafficSampler::updated, &app, [&](const netmeter::MonitorUpdate& update) {
        latest = update;
        meter.receive(update);
        statistics.receive(update);
        history.record(update);
        features.receive(update);
        refreshTray();
    });
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QObject::connect(app.styleHints(), &QStyleHints::colorSchemeChanged, &app, [&](Qt::ColorScheme) {
        if (settings.theme == netmeter::Theme::System) { rememberGeometry(); apply(); }
    });
#endif
    QObject::connect(&app, &QApplication::aboutToQuit, &app, [&] {
        rememberGeometry();
        settings.statisticsGeometry = statistics.saveGeometry();
        settings.statisticsSize = statistics.isMaximized() ? statistics.normalGeometry().size() : statistics.size();
        settings.save(persistent);
    });
    refreshTray();
    samplingThread.start();
    const QStringList statisticsViews{"statistics","interfaces","activity","history","applications","reports","quota","alerts","stopwatch"};
    const auto captureView=parser.value("capture-view");
    if (captureRequested && (statisticsViews.contains(captureView) || captureView=="history-monthly")) {
        features.initialize();
        statistics.historyPage()->setMonthly(captureView == "history-monthly");
        const auto index=captureView=="history-monthly"?3:statisticsViews.indexOf(captureView);
        statistics.selectSection(static_cast<netmeter::StatisticsWindow::Section>(index)); statistics.show();
    }
    if (parser.isSet("screenshot")) {
        const int delay = std::clamp(parser.value("capture-delay").toInt(), 1000, 120000);
        QTimer::singleShot(delay, &app, [&] {
            qInfo("Validation: capturing view");
            QPixmap capture;
            if (parser.value("capture-view") == "settings") {
                netmeter::SettingsDialog dialog(settings, latest.adapters, tray.available(), &meter);
                dialog.show();
                app.processEvents();
                capture = dialog.grab();
            } else if (statisticsViews.contains(captureView) || captureView=="history-monthly") {
                if (parser.value("capture-view") == "interfaces") statistics.selectSection(netmeter::StatisticsWindow::Section::Interfaces);
                if (parser.value("capture-view") == "activity") statistics.selectSection(netmeter::StatisticsWindow::Section::RecentActivity);
                statistics.show();
                app.processEvents();
                capture = statistics.grab();
            } else capture = meter.grab();
            if (!capture.save(parser.value("screenshot"))) app.exit(2);
            else { qInfo("Validation: capture saved; quitting"); app.quit(); }
        });
    } else if (parser.isSet("smoke-test")) QTimer::singleShot(2500, &app, &QApplication::quit);
    if (captureRequested) qInfo("Validation: starting event loop");
    const int result = app.exec();
    if (captureRequested) qInfo("Validation: event loop stopped; waiting for sampler");
    samplingThread.quit();
    samplingThread.wait();
    features.stop();
    const auto finalAppsHistory=appsHistory.stop();
    const auto finalHistory = history.stop();
    if ((finalAppsHistory.pending > 0 || !finalAppsHistory.error.isEmpty()) && !captureRequested && !parser.isSet("smoke-test"))
        QMessageBox::warning(nullptr,"App history not saved",QString("%1 app intervals could not be saved.\n%2").arg(finalAppsHistory.pending).arg(finalAppsHistory.error));
    if (finalHistory.pending > 0 && !captureRequested && !parser.isSet("smoke-test"))
        QMessageBox::warning(nullptr, "History not saved", QString("%1 intervals could not be saved before closing. Existing history is kept.\n%2")
                             .arg(finalHistory.pending).arg(finalHistory.error));
    if (captureRequested) qInfo("Validation: sampler stopped");
    return result == 0 && (!finalHistory.error.isEmpty() || finalHistory.pending > 0 || !finalAppsHistory.error.isEmpty() || finalAppsHistory.pending > 0) ? 3 : result;
}
