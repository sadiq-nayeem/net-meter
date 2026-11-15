#include "ui/FeaturePages.h"
#include "ui/StatisticsWindow.h"
#include "ui/TrayController.h"
#include "storage/HistoryService.h"
#include <QDateEdit>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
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
        auto* nav=window.findChild<QListWidget*>("statisticsNavigation");QVERIFY(nav);QCOMPARE(nav->count(),9);
        for(int n=4;n<9;++n){window.selectSection(static_cast<StatisticsWindow::Section>(n));window.show();QTest::qWait(20);}
        auto* watch=window.findChild<QWidget*>("stopwatchPage");QVERIFY(watch);
        QPushButton* start=nullptr;for(auto* button:watch->findChildren<QPushButton*>())if(button->text()=="Start / Resume")start=button;QVERIFY(start);start->click();
        MonitorUpdate update;update.sample.timestamp=Clock::now()+std::chrono::seconds(2);update.sample.adapterId="wifi";update.sample.state=SampleState::Valid;update.sample.measuredSeconds=1;update.sample.rxDelta=4096;
        update.adapters={{"wifi","Wi-Fi",true,false,std::nullopt,1}};pages.receive(update);
        bool found=false;for(auto* label:watch->findChildren<QLabel*>())if(label->text().contains("4.00 KiB"))found=true;QVERIFY(found);
        QCOMPARE(update.session.downloaded,std::uint64_t(0)); // Independent measurement never changes the monitor session.
        pages.stop();QVERIFY(history.stop().error.isEmpty());QVERIFY(apps.stop().error.isEmpty());
    }
};
QTEST_MAIN(FeatureUiTests)
#include "FeatureUiTests.moc"
