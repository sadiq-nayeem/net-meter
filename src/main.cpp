#include "core/TrafficSampler.h"
#include "platform/DesktopIntegration.h"
#include "storage/Settings.h"
#include "ui/MeterWindow.h"
#include "ui/SessionDialog.h"
#include "ui/SettingsDialog.h"
#include "ui/SingleInstance.h"
#include "ui/TrayController.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QSettings>
#include <QStyle>
#include <QStyleHints>
#include <QThread>
#include <QTimer>
#include <functional>
#include <algorithm>

namespace {
void applyTheme(netmeter::Theme theme, const QPalette& systemPalette) {
    bool dark = theme == netmeter::Theme::Dark;
    if (theme == netmeter::Theme::System) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
        dark = systemPalette.color(QPalette::Window).lightness() < 128;
#endif
    }
    if (!dark) { qApp->setPalette(systemPalette); return; }
    QPalette palette = systemPalette;
    palette.setColor(QPalette::Window, QColor("#202833"));
    palette.setColor(QPalette::WindowText, QColor("#EEF3F8"));
    palette.setColor(QPalette::Base, QColor("#18212B"));
    palette.setColor(QPalette::AlternateBase, QColor("#283440"));
    palette.setColor(QPalette::Text, QColor("#EEF3F8"));
    palette.setColor(QPalette::Button, QColor("#303D4B"));
    palette.setColor(QPalette::ButtonText, QColor("#EEF3F8"));
    palette.setColor(QPalette::Highlight, QColor("#2879AC"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, QColor("#303D4B"));
    palette.setColor(QPalette::ToolTipText, QColor("#EEF3F8"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#8795A5"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8795A5"));
    qApp->setPalette(palette);
}
} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("NetMeter");
    app.setOrganizationName("NetMeter");
    app.setApplicationVersion("0.1.0");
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
    parser.addOption({"capture-view", "Validation view: meter, settings or statistics.", "view", "meter"});
    parser.process(app);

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
    applyTheme(settings.theme, systemPalette);
    netmeter::MeterWindow meter;
    netmeter::TrayController tray(&meter);
    netmeter::SessionDialog statistics(&meter);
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
    const auto apply = [&] {
        applyTheme(settings.theme, systemPalette);
        meter.applySettings(settings, tray.available());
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
        netmeter::SettingsDialog dialog(settings, latest.adapters, tray.available(), &meter);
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
    QObject::connect(&tray, &netmeter::TrayController::adapterRequested, &app, [&](const QString& id) {
        rememberGeometry(); settings.adapterId = id; apply();
    });
    QObject::connect(&tray, &netmeter::TrayController::topmostRequested, &app, [&](bool topmost) {
        rememberGeometry(); settings.alwaysOnTop = topmost; apply();
    });
    QObject::connect(&tray, &netmeter::TrayController::pauseRequested, &app, [&](bool value) {
        paused = value;
        QMetaObject::invokeMethod(sampler, [sampler, value] { sampler->setPaused(value); }, Qt::QueuedConnection);
        refreshTray();
    });
    QObject::connect(&tray, &netmeter::TrayController::statisticsRequested, &app, [&] {
        statistics.receive(latest, settings.bits);
        statistics.show(); statistics.raise(); statistics.activateWindow();
    });
    QObject::connect(&statistics, &netmeter::SessionDialog::resetRequested, sampler, &netmeter::TrafficSampler::resetSession);
    QObject::connect(&tray, &netmeter::TrayController::availabilityChanged, &app, [&](bool available) {
        rememberGeometry();
        meter.applySettings(settings, available);
        if (!available) meter.activateMeter();
    });
    QObject::connect(&instance, &netmeter::SingleInstance::activationRequested, &meter, &netmeter::MeterWindow::activateMeter);
    QObject::connect(sampler, &netmeter::TrafficSampler::updated, &app, [&](const netmeter::MonitorUpdate& update) {
        latest = update;
        meter.receive(update);
        if (statistics.isVisible()) statistics.receive(update, settings.bits);
        refreshTray();
    });
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QObject::connect(app.styleHints(), &QStyleHints::colorSchemeChanged, &app, [&](Qt::ColorScheme) {
        if (settings.theme == netmeter::Theme::System) { rememberGeometry(); apply(); }
    });
#endif
    QObject::connect(&app, &QApplication::aboutToQuit, &app, [&] {
        rememberGeometry();
        settings.save(persistent);
    });
    refreshTray();
    samplingThread.start();
    if (parser.isSet("screenshot")) {
        const int delay = std::clamp(parser.value("capture-delay").toInt(), 1000, 120000);
        QTimer::singleShot(delay, &app, [&] {
            QPixmap capture;
            if (parser.value("capture-view") == "settings") {
                netmeter::SettingsDialog dialog(settings, latest.adapters, tray.available(), &meter);
                dialog.show();
                app.processEvents();
                capture = dialog.grab();
            } else if (parser.value("capture-view") == "statistics") {
                statistics.receive(latest, settings.bits);
                statistics.show();
                app.processEvents();
                capture = statistics.grab();
            } else capture = meter.grab();
            if (!capture.save(parser.value("screenshot"))) app.exit(2);
            else app.quit();
        });
    } else if (parser.isSet("smoke-test")) QTimer::singleShot(2500, &app, &QApplication::quit);
    const int result = app.exec();
    samplingThread.quit();
    samplingThread.wait();
    return result;
}
