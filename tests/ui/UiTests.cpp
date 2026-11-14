#include "core/TrafficSampler.h"
#include "storage/Settings.h"
#include "ui/MeterWindow.h"
#include "ui/SettingsDialog.h"
#include "ui/SingleInstance.h"
#include "ui/TrafficGraph.h"
#include "ui/TrayController.h"
#include <QComboBox>
#include <QAction>
#include <QImage>
#include <QLabel>
#include <QProcess>
#include <QMenu>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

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
        settings.save(disk);
        const auto loaded = AppSettings::load(disk);
        QCOMPARE(loaded.adapterId, settings.adapterId);
        QCOMPARE(loaded.mode, settings.mode);
        QCOMPARE(loaded.downloadColor, settings.downloadColor);
        QCOMPARE(loaded.geometry, settings.geometry);
        QCOMPARE(loaded.sizes[1], settings.sizes[1]);
        disk.setValue("v1/network/intervalMs", -500);
        disk.setValue("v1/appearance/opacity", "nan");
        disk.setValue("v1/appearance/downloadColor", "invalid");
        const auto sanitized = AppSettings::load(disk);
        QCOMPARE(sanitized.intervalMs, 500);
        QVERIFY(sanitized.opacity >= 0.3);
        QVERIFY(sanitized.downloadColor.isValid());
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
        action(QString::fromUtf8("Session statistics…"))->trigger();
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
