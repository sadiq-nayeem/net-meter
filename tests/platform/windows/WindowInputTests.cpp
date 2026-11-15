#include "ui/MeterWindow.h"
#include "ui/StatisticsWindow.h"
#include "ui/TrayController.h"
#include "platform/DesktopIntegration.h"
#include <windows.h>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMenu>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QScreen>
#include <QTemporaryDir>
#include <QtTest>

using namespace netmeter;
namespace {
LONG_PTR extendedStyle(QWidget& window) {
    return GetWindowLongPtrW(reinterpret_cast<HWND>(window.winId()), GWL_EXSTYLE);
}
struct WindowSearch { DWORD pid; HWND window = nullptr; };
BOOL CALLBACK findMeter(HWND window, LPARAM value) {
    auto* search = reinterpret_cast<WindowSearch*>(value);
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    wchar_t title[80]{};
    GetWindowTextW(window, title, 80);
    if (pid == search->pid && std::wstring(title) == L"NetMeter") { search->window = window; return FALSE; }
    return TRUE;
}
}
class WindowInputTests : public QObject {
    Q_OBJECT
private slots:
    void statisticsCaptureExitsNormally_data() {
        QTest::addColumn<QString>("view");
        QTest::newRow("overview") << QString("statistics");
        QTest::newRow("interfaces") << QString("interfaces");
        QTest::newRow("activity") << QString("activity");
        QTest::newRow("history") << QString("history");
    }
    void statisticsCaptureExitsNormally() {
        QFETCH(QString, view);
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        QProcess app;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert("QT_FORCE_STDERR_LOGGING", "1");
        app.setProcessEnvironment(environment);
        app.start(QCoreApplication::applicationDirPath() + "/netmeter.exe",
            {"--data-dir", temporary.path(), "--screenshot", temporary.path() + "/statistics.png",
             "--capture-delay", "1000", "--capture-view", view});
        QVERIFY(app.waitForStarted(3000));
        struct Stop { QProcess& p; ~Stop() { if (p.state() != QProcess::NotRunning) { p.kill(); p.waitForFinished(); } } } stop{app};
        // Allow cold native Qt/font startup on a hosted Windows VM. Keep a finite
        // budget and include child milestones so a real shutdown stall is visible.
        const bool finished = app.waitForFinished(20000);
        const auto diagnostics = app.readAllStandardError();
        QVERIFY2(finished, diagnostics.constData());
        QCOMPARE(app.exitStatus(), QProcess::NormalExit);
        QCOMPARE(app.exitCode(), 0);
        QVERIFY(QFile::exists(temporary.path() + "/statistics.png"));
    }
    void flagsAreReversibleAndOtherWindowsStayInteractive() {
        QVERIFY(supportsClickThrough());
        MeterWindow meter;
        TrayController controls(&meter);
        StatisticsWindow statistics;
        statistics.restoreWindowGeometry({}, QSize(4000, 2000));
        statistics.show();
        QVERIFY(QTest::qWaitForWindowExposed(&statistics));
        // Native frame/DPI geometry and the queued screen fit settle through the
        // event loop, rather than within a fixed 30 ms on every desktop.
        const auto geometryDetails = [&] {
            QString text;
            QDebug(&text) << "Available:" << statistics.screen()->availableGeometry()
                          << "frame:" << statistics.frameGeometry();
            return text.toUtf8();
        };
        QTRY_VERIFY2_WITH_TIMEOUT(statistics.screen()->availableGeometry().contains(statistics.frameGeometry()),
                                 geometryDetails().constData(), 2000);
        AppSettings settings;
        for (auto mode : {DisplayMode::Graph, DisplayMode::Mini, DisplayMode::Vertical}) {
            settings.mode = mode; settings.clickThrough = true;
            meter.applySettings(settings, true); meter.show(); QApplication::processEvents();
            QVERIFY(extendedStyle(meter) & WS_EX_TRANSPARENT);
            QVERIFY(meter.windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus));
            QVERIFY(!(extendedStyle(statistics) & WS_EX_TRANSPARENT));
            QVERIFY(!(extendedStyle(*controls.menu()) & WS_EX_TRANSPARENT));
            meter.applySettings(settings, false); QApplication::processEvents();
            QVERIFY(!(extendedStyle(meter) & WS_EX_TRANSPARENT));
            settings.clickThrough = false; meter.applySettings(settings, true); QApplication::processEvents();
            QVERIFY(!(extendedStyle(meter) & WS_EX_TRANSPARENT));
        }
    }
    void secondLaunchDisablesPersistedClickThrough() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        const auto path = temporary.path();
        QVERIFY(QDir().mkpath(path + "/NetMeter"));
        QSettings profile(path + "/NetMeter/NetMeter.ini", QSettings::IniFormat);
        profile.setValue("v1/window/clickThrough", true); profile.sync();
        const auto executable = QCoreApplication::applicationDirPath() + "/netmeter.exe";
        QProcess primary;
        primary.start(executable, {"--data-dir", path, "--screenshot", path + "/meter.png", "--capture-delay", "8000"});
        QVERIFY(primary.waitForStarted(3000));
        struct Stop { QProcess& p; ~Stop() { if (p.state() != QProcess::NotRunning) { p.kill(); p.waitForFinished(); } } } stop{primary};
        WindowSearch search{static_cast<DWORD>(primary.processId())};
        QTRY_VERIFY_WITH_TIMEOUT((EnumWindows(findMeter, reinterpret_cast<LPARAM>(&search)), search.window != nullptr), 5000);
        QProcess secondary;
        secondary.start(executable, {"--data-dir", path});
        QVERIFY(secondary.waitForStarted(3000));
        QTRY_VERIFY_WITH_TIMEOUT(secondary.state() == QProcess::NotRunning, 5000);
        QCOMPARE(secondary.exitCode(), 0);
        search.window = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((EnumWindows(findMeter, reinterpret_cast<LPARAM>(&search)),
            search.window && !(GetWindowLongPtrW(search.window, GWL_EXSTYLE) & WS_EX_TRANSPARENT)), 2000);
        QVERIFY(primary.waitForFinished(12000));
        QCOMPARE(primary.exitCode(), 0);
        profile.sync();
        QVERIFY(!profile.value("v1/window/clickThrough", true).toBool());
    }
};
QTEST_MAIN(WindowInputTests)
#include "WindowInputTests.moc"
