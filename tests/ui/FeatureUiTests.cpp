#include "ui/FeaturePages.h"
#include "ui/StatisticsWindow.h"
#include "ui/TrayController.h"
#include "storage/HistoryService.h"
#include "storage/HistoryStore.h"
#include <QCheckBox>
#include <QDateEdit>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>
using namespace netmeter;
class FeatureUiTests:public QObject {
    Q_OBJECT
private slots:
    void pagesAndIndependentStopwatch(){
        QTemporaryDir dir;QSettings settings(dir.filePath("preferences.ini"),QSettings::IniFormat);
        HistoryService history(dir.filePath("history.sqlite")),apps(dir.filePath("apps.sqlite"));
        StatisticsWindow window;TrayController tray(&window);FeaturePages pages(window,history,apps,settings,tray);
        auto* nav=window.findChild<QListWidget*>("statisticsNavigation");QVERIFY(nav);QCOMPARE(nav->count(),4);
        window.show();QCOMPARE(nav->count(),9); // Normal meter startup defers these pages; first show constructs them.
        for(int n=4;n<9;++n){window.selectSection(static_cast<StatisticsWindow::Section>(n));window.show();QTest::qWait(20);}
        auto* watch=window.findChild<QWidget*>("stopwatchPage");QVERIFY(watch);
        QPushButton* start=nullptr;for(auto* button:watch->findChildren<QPushButton*>())if(button->text()=="Start / Resume")start=button;QVERIFY(start);start->click();
        MonitorUpdate update;update.sample.timestamp=Clock::now()+std::chrono::seconds(2);update.sample.adapterId="wifi";update.sample.state=SampleState::Valid;update.sample.measuredSeconds=1;update.sample.rxDelta=4096;
        update.adapters={{"wifi","Wi-Fi",true,false,std::nullopt,1}};pages.receive(update);
        bool found=false;for(auto* label:watch->findChildren<QLabel*>())if(label->text().contains("4.00 KiB"))found=true;QVERIFY(found);
        QCOMPARE(update.session.downloaded,std::uint64_t(0)); // Independent measurement never changes the monitor session.
        pages.stop();QVERIFY(history.stop().error.isEmpty());QVERIFY(apps.stop().error.isEmpty());
    }
    void savedUsageAlertsSurviveRestartAndToggle(){
        QTemporaryDir dir;QSettings settings(dir.filePath("preferences.ini"),QSettings::IniFormat);
        settings.setValue("features/alerts/daily",0.001);settings.setValue("features/alerts/monthly",0.001);
        settings.setValue("features/quota/enabled",true);settings.setValue("features/quota/gb",0.001);
        const auto now=QDateTime::currentMSecsSinceEpoch();
        {HistoryStore store;QVERIFY(store.open(dir.filePath("history.sqlite")));QVERIFY(store.append({{now,1000,"wifi","Wi-Fi",2000000,0,false}},"one",365,now));}
        HistoryService history(dir.filePath("history.sqlite")),apps(dir.filePath("apps.sqlite"));
        {
            StatisticsWindow window;TrayController tray(&window);FeaturePages pages(window,history,apps,settings,tray);
            auto* alerts=window.findChild<QWidget*>("alertsPage")->findChild<QTableWidget*>();QVERIFY(alerts);QTRY_COMPARE_WITH_TIMEOUT(alerts->rowCount(),3,5000);
            QCheckBox* quota=nullptr;for(auto* check:window.findChildren<QCheckBox*>())if(check->text()=="Enable quota tracking")quota=check;QVERIFY(quota);
            QSignalSpy results(&history,&HistoryService::resultReady);quota->setChecked(false);quota->setChecked(true);
            QTRY_VERIFY_WITH_TIMEOUT(!results.isEmpty(),5000);QCOMPARE(alerts->rowCount(),3);pages.stop();
        }
        {
            StatisticsWindow window;TrayController tray(&window);QSignalSpy results(&history,&HistoryService::resultReady);FeaturePages pages(window,history,apps,settings,tray);
            QTRY_VERIFY_WITH_TIMEOUT(results.size()>=5,5000);
            auto* alerts=window.findChild<QWidget*>("alertsPage")->findChild<QTableWidget*>();QVERIFY(alerts);QCOMPARE(alerts->rowCount(),3);pages.stop();
        }
        QVERIFY(history.stop().error.isEmpty());QVERIFY(apps.stop().error.isEmpty());
    }
};
QTEST_MAIN(FeatureUiTests)
#include "FeatureUiTests.moc"
