#include "core/TrafficSampler.h"
#include "storage/Settings.h"
#include "ui/MeterWindow.h"
#include "ui/SettingsDialog.h"
#include "ui/SingleInstance.h"
#include "ui/TrafficGraph.h"
#include "ui/TrayController.h"
#include "ui/StatisticsWindow.h"
#include "ui/HistoryPage.h"
#include "ui/Theme.h"
#include "platform/DesktopIntegration.h"
#include <QComboBox>
#include <QDateEdit>
#include <QAction>
#include <QImage>
#include <QFrame>
#include <QStyleHints>
#include <QLabel>
#include <QProcess>
#include <QMenu>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QListWidget>
#include <QProgressBar>
#include <QTableWidget>
#include <QCheckBox>
#include <QtTest>
#include <limits>

using namespace netmeter;
class FakeProvider : public INetworkProvider {
public:
    NetworkSnapshot snapshot() override {
        const auto now = Clock::now();
        return {{{"fake", "Test adapter", true, false, NetworkCounters{"fake", count_ += 100, count_, now}}}, "fake", {}};
    }
private:
    std::uint64_t count_ = 0;
};
class UiTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        qApp->setQuitOnLastWindowClosed(false);
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName("NetMeterTests");
        QCoreApplication::setOrganizationName("NetMeterTests");
        qRegisterMetaType<MonitorUpdate>();
    }
    void settingsRoundTripAndBounds() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings disk(directory.filePath("settings.ini"), QSettings::IniFormat);
        auto settings = AppSettings::load(disk);
        QVERIFY(!settings.autostart);
        QCOMPARE(settings.intervalMs, 1000);
        settings.adapterId = "stable-id";
        settings.mode = DisplayMode::Vertical;
        settings.theme = Theme::Dark;
        settings.downloadColor = QColor("#123456");
        settings.geometry = QRect(100, 200, 350, 210);
        settings.sizes[1] = QSize(400, 70);
        settings.clickThrough = true;
        settings.statisticsGeometry = QByteArray("geometry-roundtrip");
        settings.statisticsSize = QSize(1000, 700);
        settings.historyEnabled = false; settings.historyRetentionDays = 90;
        settings.save(disk);
        const auto loaded = AppSettings::load(disk);
        QCOMPARE(loaded.adapterId, settings.adapterId);
        QCOMPARE(loaded.mode, settings.mode);
        QCOMPARE(loaded.downloadColor, settings.downloadColor);
        QCOMPARE(loaded.geometry, settings.geometry);
        QCOMPARE(loaded.sizes[1], settings.sizes[1]);
        QVERIFY(loaded.clickThrough);
        QCOMPARE(loaded.statisticsGeometry, settings.statisticsGeometry);
        QCOMPARE(loaded.statisticsSize, settings.statisticsSize);
        QVERIFY(!loaded.historyEnabled); QCOMPARE(loaded.historyRetentionDays, 90);
        disk.setValue("v1/network/intervalMs", -500);
        disk.setValue("v1/appearance/opacity", "nan");
        disk.setValue("v1/appearance/downloadColor", "invalid");
        disk.setValue("v1/history/retentionDays", 99999);
        const auto sanitized = AppSettings::load(disk);
        QCOMPARE(sanitized.intervalMs, 500);
        QVERIFY(sanitized.opacity >= 0.3);
        QVERIFY(sanitized.downloadColor.isValid());
        QCOMPARE(sanitized.historyRetentionDays, 1095);
    }
    void explicitThemesOverrideDarkSystemAndSwitchBothWindows() {
        const auto original = QApplication::palette();
        struct Restore { QPalette palette; ~Restore() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
            QGuiApplication::styleHints()->unsetColorScheme();
#endif
            qApp->setPalette(palette);
        } } restore{original};
        auto darkSystem = original;
        darkSystem.setColor(QPalette::Window, QColor("#101010"));
        MeterWindow meter;
        StatisticsWindow statistics;
        AppSettings settings;
        for (auto theme : {Theme::Dark, Theme::Light, Theme::Dark, Theme::Light}) {
            settings.theme = theme;
            applyApplicationTheme(theme, darkSystem);
            meter.applySettings(settings, false);
            statistics.applyPreferences(settings, false, false);
            meter.show(); statistics.show();
            QTest::qWait(10);
            const bool dark = theme == Theme::Dark;
            QCOMPARE(QApplication::palette().color(QPalette::Window).lightness() < 128, dark);
            QCOMPARE(meter.grab().toImage().pixelColor(3, 3).lightness() < 128, dark);
            auto* rail = statistics.findChild<QFrame*>("navigationRail");
            QVERIFY(rail);
            QCOMPARE(rail->grab().toImage().pixelColor(3, 3).lightness() < 128, dark);
        }
    }
    void layoutAndRealStates() {
        MeterWindow window;
        AppSettings settings;
        MonitorUpdate update;
        update.adapterName = std::string(300, 'a');
        update.sample.state = SampleState::Disconnected;
        window.applySettings(settings, false);
        window.receive(update);
        window.show();
        QTest::qWait(20);
        QCOMPARE(window.findChild<QLabel*>("downloadRate")->text(), QString::fromUtf8("↓ —"));
        QVERIFY(window.findChild<QLabel*>("connectionStatus")->text().length() < 300);
        update.sample.state = SampleState::Valid;
        update.sample.downloadBps = 1024;
        update.sample.uploadBps = 512;
        window.receive(update);
        QVERIFY(window.findChild<QLabel*>("downloadRate")->text().contains("1.00 KiB/s"));
        update.sample.adapterId = "replacement";
        update.sample.state = SampleState::WarmingUp;
        window.receive(update);
        QCOMPARE(window.findChild<TrafficGraph*>()->buffer().samples().size(), std::size_t(1));
        for (auto mode : {DisplayMode::Mini, DisplayMode::Vertical, DisplayMode::Graph}) {
            settings.mode = mode;
            settings.fontScale = 1.5;
            window.applySettings(settings, false);
            QTest::qWait(10);
            QCOMPARE(window.displayMode(), mode);
            QCOMPARE(window.findChild<TrafficGraph*>()->isVisible(), mode == DisplayMode::Graph);
            QVERIFY(window.findChild<QLabel*>("downloadRate")->isVisible());
            QVERIFY(!window.findChild<QLabel*>("downloadRate")->geometry().intersects(window.findChild<QLabel*>("uploadRate")->geometry()));
        }
        window.hide();
        window.activateMeter();
        QVERIFY(window.isVisible());
    }
    void geometryRecovery() {
        const QList<QRect> screens{QRect(0, 0, 1920, 1040), QRect(-1280, 0, 1280, 1024)};
        const auto recovered = MeterWindow::visibleGeometry(QRect(50000, -50000, 350, 200), screens);
        QVERIFY(screens[0].contains(recovered));
        const auto left = MeterWindow::visibleGeometry(QRect(-1200, 20, 350, 200), screens);
        QCOMPARE(left.topLeft(), QPoint(-1200, 20));
        const auto huge = MeterWindow::visibleGeometry(QRect(0, 0, 10000, 10000), screens);
        QVERIFY(screens[0].contains(huge));
    }
    void meterCloseRemainsRecoverable() {
        MeterWindow window;
        QSignalSpy close(&window, &MeterWindow::closeRequested);
        QSignalSpy destroyed(&window, &QObject::destroyed);
        window.show();
        QVERIFY(window.close());
        QCOMPARE(close.size(), 1);
        QVERIFY(!window.isVisible());
        QCOMPARE(destroyed.size(), 0);
        window.activateMeter();
        QVERIFY(window.isVisible());
    }
    void disappearedAdapterDialog() {
        AppSettings settings;
        settings.adapterId = "missing";
        SettingsDialog dialog(settings, {}, false);
        QCOMPARE(dialog.result().adapterId, QString("missing"));
        QVERIFY(!dialog.result().trayOnly);
        auto* interval = dialog.findChild<QSpinBox*>("sampleInterval");
        interval->setValue(9999);
        QCOMPARE(dialog.result().intervalMs, 2000);
    }
    void graphBoundsAndGaps() {
        TrafficGraph graph;
        graph.resize(320, 130);
        TrafficSample sample;
        sample.state = SampleState::Valid;
        sample.downloadBps = 500;
        for (int i = 0; i < 2000; ++i) {
            sample.timestamp = TimePoint{} + std::chrono::milliseconds(i * 500);
            sample.state = i % 3 == 0 ? SampleState::Gap : SampleState::Valid;
            graph.append(sample);
        }
        QVERIFY(graph.buffer().samples().size() <= 121);
        QImage image(graph.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        graph.render(&image);
        QVERIFY(!image.isNull());
    }
    void trayControlsAndFallback() {
        MeterWindow window;
        TrayController controls(&window);
        AppSettings settings;
        settings.adapterId = "missing";
        controls.refresh(settings, {}, true, false);
        auto* menu = controls.menu();
        const auto action = [&](const QString& text) -> QAction* {
            for (auto* item : menu->actions()) if (item->text() == text) return item;
            return nullptr;
        };
        QVERIFY(action("Hide meter"));
        QCOMPARE(action("Hide meter")->isEnabled(), controls.available());
        QSignalSpy pause(&controls, &TrayController::pauseRequested);
        action("Pause monitoring")->trigger();
        QCOMPARE(pause.size(), 1);
        QCOMPARE(pause.first().first().toBool(), true);
        QSignalSpy preferences(&controls, &TrayController::settingsRequested);
        action(QString::fromUtf8("Settings…"))->trigger();
        QCOMPARE(preferences.size(), 1);
        QSignalSpy statistics(&controls, &TrayController::statisticsRequested);
        action(QString::fromUtf8("Statistics…"))->trigger();
        QCOMPARE(statistics.size(), 1);
        QSignalSpy exit(&controls, &TrayController::exitRequested);
        action("Exit NetMeter")->trigger();
        QCOMPARE(exit.size(), 1);
        auto* adapters = action("Network interface")->menu();
        QVERIFY(adapters);
        QMetaObject::invokeMethod(adapters, "aboutToShow", Qt::DirectConnection);
        QVERIFY(adapters->actions().last()->isChecked());
        QSignalSpy selection(&controls, &TrayController::adapterRequested);
        adapters->actions().first()->trigger();
        QCOMPARE(selection.first().first().toString(), QString());
        QVERIFY(!menu->parentWidget());
        QCOMPARE(action("Click-through meter")->isEnabled(), controls.available() && supportsClickThrough());
    }
    void workerSchedulingAndPause() {
        QThread thread;
        auto* sampler = new TrafficSampler(std::make_unique<FakeProvider>());
        sampler->configure("", 500);
        sampler->moveToThread(&thread);
        connect(&thread, &QThread::started, sampler, &TrafficSampler::start);
        connect(&thread, &QThread::finished, sampler, &QObject::deleteLater);
        QSignalSpy updates(sampler, &TrafficSampler::updated);
        thread.start();
        // RAII guarantees teardown even when an assertion fails.
        struct Stop { QThread& thread; ~Stop() { thread.quit(); thread.wait(); } } stop{thread};
        QTRY_VERIFY_WITH_TIMEOUT(updates.size() >= 2, 3000);
        auto update = qvariant_cast<MonitorUpdate>(updates.last().at(0));
        QVERIFY(update.sample.valid());
        QVERIFY(update.observedUtc.has_value());
        QMetaObject::invokeMethod(sampler, [sampler] { sampler->setPaused(true); }, Qt::QueuedConnection);
        QTRY_VERIFY_WITH_TIMEOUT(qvariant_cast<MonitorUpdate>(updates.last().at(0)).sample.state == SampleState::Paused, 2000);
        const auto downloaded = qvariant_cast<MonitorUpdate>(updates.last().at(0)).session.downloaded;
        QMetaObject::invokeMethod(sampler, [sampler] { sampler->setPaused(false); }, Qt::QueuedConnection);
        QTRY_VERIFY_WITH_TIMEOUT(qvariant_cast<MonitorUpdate>(updates.last().at(0)).sample.state == SampleState::WarmingUp, 2000);
        QCOMPARE(qvariant_cast<MonitorUpdate>(updates.last().at(0)).session.downloaded, downloaded);
    }
    void graphDoesNotBridgeGaps_data() {
        QTest::addColumn<bool>("missing");
        QTest::newRow("explicit-invalid") << false;
        QTest::newRow("missing-interval") << true;
    }
    void graphDoesNotBridgeGaps() {
        QFETCH(bool, missing);
        TrafficGraph graph;
        graph.resize(600, 160);
        graph.setAppearance(QColor("#0044ff"), QColor("#00aa00"), QColor("#777777"), false, 1000, 1000);
        for (int i = 0; i <= 60; ++i) {
            const bool gap = i >= 20 && i <= 39;
            if (gap && missing) continue;
            TrafficSample sample;
            sample.timestamp = TimePoint{} + std::chrono::seconds(i);
            sample.state = gap ? SampleState::Gap : SampleState::Valid;
            sample.downloadBps = 500;
            graph.append(sample);
        }
        QImage image(graph.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        graph.render(&image);
        const auto hasBlue = [&](int x) {
            for (int y = 77; y <= 85; ++y) {
                const auto color = image.pixelColor(x, y);
                if (color.blue() > color.red() + 80 && color.blue() > color.green() + 80) return true;
            }
            return false;
        };
        QVERIFY(hasBlue(150));
        QVERIFY(!hasBlue(300));
        QVERIFY(hasBlue(500));
    }
    void singleInstanceActivation() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        SingleInstance first(directory.path());
        QVERIFY2(first.acquire() == SingleInstance::Result::Primary, qPrintable(first.error()));
        QSignalSpy activated(&first, &SingleInstance::activationRequested);
        QProcess second;
        second.start(QCoreApplication::applicationFilePath(), {"--instance-client", directory.path()});
        QVERIFY(second.waitForStarted(2000));
        QTRY_VERIFY_WITH_TIMEOUT(second.state() == QProcess::NotRunning, 8000);
        QCOMPARE(second.exitStatus(), QProcess::NormalExit);
        QCOMPARE(second.exitCode(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(activated.size(), 1, 2000);
    }
    void clickThroughRequiresRecoveryAndCapability() {
        AppSettings settings;
        settings.clickThrough = true;
        MeterWindow meter;
        meter.applySettings(settings, false);
        QVERIFY(!meter.clickThroughActive());
        meter.applySettings(settings, true);
        QCOMPARE(meter.clickThroughActive(), supportsClickThrough());
        SettingsDialog dialog(settings, {}, false);
        QVERIFY(!dialog.findChild<QCheckBox*>("clickThroughSetting")->isEnabled());
        QVERIFY(!dialog.result().clickThrough);
        StatisticsWindow statistics;
        statistics.applyPreferences(settings, false, false);
        QVERIFY(!statistics.findChild<QAction*>("statisticsClickThrough")->isEnabled());
        QVERIFY(!statistics.windowFlags().testFlag(Qt::WindowTransparentForInput));
    }
    void statisticsWorkspaceAndCsv() {
        StatisticsWindow window;
        AppSettings settings;
        window.applyPreferences(settings, false, false);
        MonitorUpdate update;
        const auto start = Clock::now();
        update.adapterName = "Wi-Fi, \"Office\"";
        update.sample.timestamp = start;
        update.sample.adapterId = "wifi";
        update.sample.state = SampleState::Valid;
        update.sample.rxDelta = 2048; update.sample.txDelta = 1024;
        update.sample.downloadBps = 2048; update.sample.uploadBps = 1024;
        update.sample.measuredSeconds = 1;
        update.session.started = start;
        update.session.elapsedSeconds = 10;
        update.session.measuredSeconds = 2;
        update.session.downloaded = 4096; update.session.uploaded = 2048;
        update.session.validSamples = 2;
        update.session.peakDownloadBps = 3072; update.session.peakUploadBps = 2048;
        update.session.interfaces.push_back({"wifi", update.adapterName, 4096, 2048, 2, 3072, 2048, 2});
        update.adapters.push_back({"wifi", update.adapterName, true, false, NetworkCounters{"wifi", 999999, 888888, start}});
        window.receive(update); window.receive(update);
        QCOMPARE(window.activityCount(), std::size_t(1));
        window.show(); QTest::qWait(20);
        QVERIFY(window.isWindow());
        QVERIFY(!window.windowFlags().testFlag(Qt::FramelessWindowHint));
        QCOMPARE(window.findChild<QLabel*>("sessionDownloaded")->text(), QString("4.00 KiB"));
        QCOMPARE(window.findChild<QLabel*>("sessionAverageDownload")->text(), QString("2.00 KiB/s"));
        QCOMPARE(window.findChild<QProgressBar*>("sessionCoverage")->value(), 20);
        auto* navigation = window.findChild<QListWidget*>("statisticsNavigation");
        navigation->setCurrentRow(1);
        QCOMPARE(window.findChild<QTableWidget*>("sessionInterfaceTable")->rowCount(), 1);
        QVERIFY(window.findChild<QTableWidget*>("systemInterfaceTable")->item(0, 2)->text() != "4.00 KiB");
        navigation->setCurrentRow(2);
        QCOMPARE(window.findChild<QTableWidget*>("recentActivityTable")->rowCount(), 1);
        const auto csv = window.csvSnapshot();
        QVERIFY(csv.contains("\"Wi-Fi, \"\"Office\"\"\""));
        QVERIFY(csv.contains("\"2048.000000\""));
        QVERIFY(!csv.contains("999999")); // System counters are not mislabeled as session usage.
        QVERIFY(csv.contains("\"Elapsed seconds\""));
        QSignalSpy exit(&window, &StatisticsWindow::exitRequested);
        window.findChild<QAction*>("statisticsExit")->trigger();
        QCOMPARE(exit.size(), 1);
        auto* range = window.findChild<QComboBox*>("statisticsChartRange");
        range->setCurrentIndex(2);
        QCOMPARE(window.findChild<TrafficGraph*>()->timeWindow(), 900);
        window.close();
        QVERIFY(!window.isVisible());
        update.sample.timestamp += std::chrono::seconds(1);
        update.sample.state = SampleState::Paused;
        window.receive(update);
        QCOMPARE(window.activityCount(), std::size_t(2));
        window.show(); QTest::qWait(10);
        QCOMPARE(window.findChild<QLabel*>("sessionCurrentDownload")->text(), QString::fromUtf8("—"));
        QCOMPARE(window.findChild<QTableWidget*>("recentActivityTable")->item(0, 5)->text(), QString("Paused"));
        update.adapterName = "=2+2";
        update.sample.timestamp += std::chrono::seconds(1);
        window.receive(update);
        QVERIFY(window.csvSnapshot().contains("\"'=2+2\""));
        update.session = {};
        update.session.started = start + std::chrono::seconds(20);
        update.sample.timestamp += std::chrono::seconds(1);
        update.sample.state = SampleState::WarmingUp;
        window.receive(update);
        QCOMPARE(window.activityCount(), std::size_t(1));
        QCOMPARE(window.findChild<TrafficGraph*>()->buffer().samples().size(), std::size_t(1));
        QCOMPARE(window.findChild<QLabel*>("sessionAverageDownload")->text(), QString::fromUtf8("—"));
        QVERIFY(!window.csvSnapshot().contains("\"4096\""));
    }
    void statisticsHistoryWhileHiddenIsBounded() {
        StatisticsWindow window;
        MonitorUpdate update;
        update.session.started = Clock::now();
        for (int i = 0; i < 2200; ++i) {
            update.sample.timestamp = update.session.started + std::chrono::milliseconds(500 * i);
            update.sample.state = SampleState::Valid;
            window.receive(update);
        }
        QCOMPARE(window.activityCount(), std::size_t(120));
        QVERIFY(window.findChild<TrafficGraph*>()->buffer().samples().size() <= 1802);
    }
    void savedHistoryCalendarCsvAndMissingCoverage() {
        HistoryPage page;
        page.findChild<QDateEdit*>("historyFrom")->setDate(QDate(2024, 3, 10));
        page.findChild<QDateEdit*>("historyThrough")->setDate(QDate(2024, 3, 11));
        QSignalSpy requests(&page, &HistoryPage::queryRequested); page.reload();
        HistoryResult result; result.query = qvariant_cast<HistoryQuery>(requests.last().first());
        result.query.zone = QTimeZone("America/New_York");
        result.rows.push_back({QDate(2024, 3, 10), std::numeric_limits<std::uint64_t>::max(), 1, 23 * 3600 * qint64(1000), false, false});
        result.interfaces.push_back({"=2+2", "Quoted, \"adapter\""});
        page.receive(result);
        auto* table = page.findChild<QTableWidget*>("historyTable"); QCOMPARE(table->rowCount(), 2);
        QCOMPARE(table->item(1, 5)->text(), QString("100.00%"));
        QCOMPARE(table->item(0, 4)->text(), QString("No saved samples"));
        const auto csv = page.csvSnapshot(); QVERIFY(csv.contains("18446744073709551615")); QVERIFY(csv.contains("Not recorded"));
        auto* interfaces = page.findChild<QComboBox*>("historyInterface"); interfaces->setCurrentIndex(1);
        QVERIFY(page.csvSnapshot().isEmpty()); // Never export stale data while a new filter is loading.
        result.query = qvariant_cast<HistoryQuery>(requests.last().first()); result.query.zone = QTimeZone("America/New_York");
        page.receive(result); QVERIFY(page.csvSnapshot().contains("\"'=2+2\""));
        page.reload(); const auto latest = qvariant_cast<HistoryQuery>(requests.last().first());
        page.receive(result); QVERIFY(page.csvSnapshot().isEmpty()); // Stale response ignored.
        result.query = latest; result.error = "Storage unavailable"; page.receive(result);
        QCOMPARE(table->rowCount(), 0); QVERIFY(page.csvSnapshot().isEmpty());
        QVERIFY(page.findChild<QLabel*>("historyNotice")->text().contains("Storage unavailable"));
        page.setMonthly(true); result = {}; result.query = qvariant_cast<HistoryQuery>(requests.last().first());
        QVERIFY(result.query.monthly);
        result.rows.push_back({QDate(2024, 3, 1), 100, 50, 1000, false, false}); page.receive(result);
        QCOMPARE(table->rowCount(), 1); QCOMPARE(table->item(0, 0)->text(), QString("2024-03"));
    }
    void historyControlsAndStorageErrorsAreVisible() {
        HistoryPage page; QSignalSpy preferences(&page, &HistoryPage::preferencesRequested);
        page.setPreferences(false, 60); QCOMPARE(preferences.size(), 0);
        page.findChild<QCheckBox*>("historyEnabled")->setChecked(true);
        QCOMPARE(preferences.size(), 1); QVERIFY(preferences.last()[0].toBool()); QCOMPARE(preferences.last()[1].toInt(), 60);
        HistoryStatus status; status.error = "Database full"; status.dropped = 4; page.setStatus(status);
        QVERIFY(page.findChild<QLabel*>("historyStatus")->text().contains("Database full"));
        QVERIFY(page.findChild<QLabel*>("historyStatus")->text().contains("4 intervals"));
        MeterWindow meter; meter.applySettings({}, false); meter.setHistoryWarning(status.error);
        QVERIFY(meter.findChild<QLabel*>("connectionStatus")->text().startsWith("History needs attention"));
        QVERIFY(meter.toolTip().contains("Database full"));
        meter.setHistoryWarning({}); QVERIFY(!meter.toolTip().contains("Database full"));
    }
};
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (app.arguments().size() == 3 && app.arguments()[1] == "--instance-client") {
        SingleInstance client(app.arguments()[2]);
        return client.acquire() == SingleInstance::Result::ActivatedExisting ? 0 : 2;
    }
    UiTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "UiTests.moc"
