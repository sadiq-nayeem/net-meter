#include "FeaturePages.h"
#include "StatisticsWindow.h"
#include "TrayController.h"
#include "core/AppController.h"
#include "core/Stopwatch.h"
#include "core/AlertRules.h"
#include "core/UnitFormatter.h"
#include "storage/HistoryService.h"
#include "storage/Analytics.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QPainter>
#include <QSaveFile>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace netmeter {
namespace {
class NumberItem final : public QTableWidgetItem {
public:
    NumberItem(const QString& text,double number):QTableWidgetItem(text),number_(number){}
    bool operator<(const QTableWidgetItem& other) const override {
        const auto* item=dynamic_cast<const NumberItem*>(&other);
        return item?number_<item->number_:QTableWidgetItem::operator<(other);
    }
private: double number_;
};
QLabel* label(QVBoxLayout* layout, const QString& text) { auto* value=new QLabel(text); value->setWordWrap(true); value->setTextInteractionFlags(Qt::TextSelectableByMouse); layout->addWidget(value); return value; }
QWidget* page(const QString& title, QVBoxLayout*& layout) {
    auto* widget=new QWidget; layout=new QVBoxLayout(widget); layout->setContentsMargins(22,18,22,18); layout->setSpacing(12);
    auto* heading=label(layout,title); auto font=heading->font(); font.setPointSizeF(font.pointSizeF()*1.65); font.setBold(true); heading->setFont(font); return widget;
}
QPushButton* button(QHBoxLayout* row, const QString& text, const std::function<void()>& action) {
    auto* value=new QPushButton(text); row->addWidget(value); QObject::connect(value,&QPushButton::clicked,value,action); return value;
}
QTableWidget* table(QVBoxLayout* layout, const QStringList& columns) {
    auto* value=new QTableWidget(0,int(columns.size())); value->setHorizontalHeaderLabels(columns);
    value->setEditTriggers(QAbstractItemView::NoEditTriggers); value->setSelectionBehavior(QAbstractItemView::SelectRows);
    value->setAlternatingRowColors(true); value->verticalHeader()->hide(); value->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    value->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch); value->setMinimumHeight(155); layout->addWidget(value,1); return value;
}
void cell(QTableWidget* widget, int row, int column, const QString& text, const QString& tooltip={}) {
    auto* item=new QTableWidgetItem(text); item->setToolTip(tooltip.isEmpty()?text:tooltip); widget->setItem(row,column,item);
}
void numberCell(QTableWidget* widget,int row,int column,const QString& text,double number){widget->setItem(row,column,new NumberItem(text,number));}
QString bytes(std::uint64_t value) { return formatBytes(value); }
QString elapsed(double seconds) { const auto n=qint64(std::max(0.0,seconds)); return QString("%1:%2:%3").arg(n/3600).arg(n/60%60,2,10,QChar('0')).arg(n%60,2,10,QChar('0')); }
QString escapedCsv(const QStringList& fields) { QStringList out; for (const auto& field:fields) out<<csvField(field); return out.join(',')+"\r\n"; }
void save(QWidget* parent, const QString& name, const QByteArray& content, const QString& filter="CSV (*.csv)") {
    if(content.isEmpty()) { QMessageBox::information(parent,"Export","Load the data before exporting."); return; }
    const auto file=QFileDialog::getSaveFileName(parent,"Export",name,filter); if(file.isEmpty()) return;
    QSaveFile target(file);
    if(!target.open(QIODevice::WriteOnly) || target.write(content)!=content.size() || !target.commit()) QMessageBox::warning(parent,"Export failed",target.errorString());
}
QDateEdit* date(QDate value) { auto* edit=new QDateEdit(value); edit->setCalendarPopup(true); edit->setDisplayFormat("yyyy-MM-dd"); return edit; }
class ReportChart final : public QWidget {
public:
    HistoryResult result;
    ReportChart() { setMinimumHeight(110); setMaximumHeight(160); setAccessibleName("Daily recorded usage chart; blank days have no samples"); }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this); painter.fillRect(rect(),palette().alternateBase()); if(!result.error.isEmpty()) return;
        double maximum=1; for(const auto& row:result.rows) maximum=std::max(maximum,double(row.downloaded)+double(row.uploaded));
        const auto count=result.query.from.daysTo(result.query.through)+1; if(count<=0)return;
        for(const auto& row:result.rows) {
            const auto width=double(this->width())/count, x=result.query.from.daysTo(row.period)*width;
            const auto rx=double(row.downloaded)/maximum*(height()-8),tx=double(row.uploaded)/maximum*(height()-8);
            painter.fillRect(QRectF(x,height()-rx,std::max(1.0,width-1),rx),QColor("#2783b7"));
            painter.fillRect(QRectF(x,height()-rx-tx,std::max(1.0,width-1),tx),QColor("#2f956c"));
        }
    }
};
}
struct FeaturePages::State {
    FeaturePages& owner; StatisticsWindow& window; HistoryService& history; HistoryService& appsHistory; QSettings& settings; TrayController& tray;
    AppController apps; Stopwatch stopwatch; AlertRules rules; MonitorUpdate latest; bool paused=false;
    QTimer timer; quint64 requests=0, appRequest=0, quotaRequest=0, reportRequest=0; int ticks=0;
    QWidget *appsPage=nullptr,*reportPage=nullptr,*quotaPage=nullptr,*alertsPage=nullptr,*watchPage=nullptr;
    QLabel *appState,*appScope,*appSavedState,*reportSummary,*comparison,*quotaSummary,*quotaCoverage,*watchSummary,*trafficAlertState;
    QTableWidget *appLive,*appSaved,*reportTable,*alertTable,*laps;
    QDateEdit *appFrom,*appThrough,*reportFrom,*reportThrough;
    QComboBox *reportInterface,*quotaInterface,*quotaMetric;
    QCheckBox *quotaEnabled,*notificationEnabled,*disconnectEnabled;
    QDoubleSpinBox *quotaLimit,*downThreshold,*upThreshold,*dailyThreshold,*monthlyThreshold;
    QSpinBox *cycleDay,*warning,*critical,*sustained,*cooldown;
    QProgressBar* quotaProgress; ReportChart* chart;
    QPushButton *appStart,*appStop,*watchStart,*watchPause;
    HistoryResult appResult,reportResult,previousResult; bool appLoaded=false,reportLoaded=false,previousLoaded=false;
    QString currentInterface,planId,quotaFingerprint; QTimeZone quotaZone; std::vector<std::pair<QDateTime,QString>> alerts;
    qint64 lastHistorySaved=0; QDate quotaDate,trafficAlertDate;quint64 trafficAlertRequest=0;
    State(FeaturePages& own,StatisticsWindow& win,HistoryService& hist,HistoryService& ah,QSettings& pref,TrayController& tr)
        :owner(own),window(win),history(hist),appsHistory(ah),settings(pref),tray(tr) {
        makeApps(); makeReports(); makeQuota(); makeAlerts(); makeStopwatch();
        QObject::connect(&apps,&AppController::changed,&owner,[this]{ refreshApps(); });
        QObject::connect(&apps,&AppController::accepted,&owner,[this](const AppFrame& frame){
            if(apps.accounting().incomplete()) appsHistory.noteCollectionLoss();
            const auto ms=std::max<qint64>(1,qint64(std::llround(frame.seconds*1000)));
            const auto utc=std::chrono::duration_cast<std::chrono::milliseconds>(frame.utc.time_since_epoch()).count();
            const auto began=frame.timestamp-std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(frame.seconds));
            for(const auto& delta:frame.entries) appsHistory.recordAccepted({utc,ms,QString::fromStdString(frame.interfaceId)+QChar(0x1f)+QString::fromStdString(delta.id),QString::fromStdString(delta.name),delta.rx,delta.tx,frame.clockAdjusted},began);
        });
        QObject::connect(&appsHistory,&HistoryService::resultReady,&owner,[this](const HistoryResult& result){
            if(result.query.requestId!=appRequest)return;
            appResult=result; appLoaded=true; renderAppHistory();
        });
        QObject::connect(&appsHistory,&HistoryService::statusChanged,&owner,[this](const HistoryStatus& status){
            if(!status.error.isEmpty()) appSavedState->setText("App history storage error: "+status.error);
            if(status.dropped) appSavedState->setText(QString("%1 app intervals could not be saved.").arg(status.dropped));
        });
        QObject::connect(&history,&HistoryService::resultReady,&owner,[this](const HistoryResult& result){
            if(result.query.channel==1 && result.query.requestId==quotaRequest) renderQuota(result);
            if((result.query.channel==2 || result.query.channel==3) && result.query.requestId==reportRequest) {
                if(result.query.channel==2){reportResult=result;reportLoaded=true;} else {previousResult=result;previousLoaded=true;}
                renderReports();
            }
            if((result.query.channel==4||result.query.channel==5)&&result.query.requestId==trafficAlertRequest) checkTrafficAlert(result);
        });
        QObject::connect(&history,&HistoryService::statusChanged,&owner,[this](const HistoryStatus& status){
            if(!status.error.isEmpty()) { quotaSummary->setText("Quota data unavailable: "+status.error);quotaProgress->setValue(0); }
            if(status.lastSavedUtcMs!=lastHistorySaved){lastHistorySaved=status.lastSavedUtcMs;queryQuota();queryTrafficAlerts();if(reportPage->isVisible())queryReport();}
        });
        timer.setInterval(1000); QObject::connect(&timer,&QTimer::timeout,&owner,[this]{
            refreshWatch(); ++ticks;
            const auto today=QDateTime::currentDateTimeUtc().toTimeZone(quotaZone).date();
            if(today!=quotaDate){quotaDate=today;queryQuota();}
            if(QDate::currentDate()!=trafficAlertDate){trafficAlertDate=QDate::currentDate();queryTrafficAlerts();}
            if(ticks%5==0){if(appsPage->isVisible())queryApps();if(reportPage->isVisible())queryReport();}
        });timer.start();queryQuota();queryApps();queryReport();queryTrafficAlerts();
    }
    void add(const QString& name,QWidget* widget){window.addSection(name,widget);}
    void makeApps(){
        QVBoxLayout* layout;appsPage=page("Applications",layout);appsPage->setObjectName("applicationsPage");
        label(layout,"Optional, local metadata accounting. Starting may request administrator permission. No packet contents are read. Collection stops when NetMeter closes.");
        appScope=label(layout,"Waiting for the selected interface."); appState=label(layout,apps.status());
        auto* actions=new QHBoxLayout;layout->addLayout(actions);
        appStart=button(actions,"Start per-app collection",[this]{apps.start();});appStop=button(actions,"Stop",[this]{apps.stop();});
        button(actions,"Reset app session",[this]{apps.resetSession();});actions->addStretch();
        label(layout,"This app session · totals follow the interfaces you selected over time");
        appLive=table(layout,{"Application","Download/s","Upload/s","Downloaded","Uploaded"});appLive->setObjectName("appSessionTable");
        label(layout,"Saved app usage · current selected interface");
        auto* range=new QHBoxLayout;layout->addLayout(range);appFrom=date(QDate::currentDate().addDays(1-QDate::currentDate().day()));appThrough=date(QDate::currentDate());
        range->addWidget(appFrom);range->addWidget(new QLabel("to"));range->addWidget(appThrough);
        auto* appPresets=new QComboBox;appPresets->addItems({"This month","Today","Yesterday","Last 7 days"});range->addWidget(appPresets);range->addStretch();
        QObject::connect(appPresets,&QComboBox::activated,&owner,[this](int index){const auto today=QDate::currentDate();appThrough->setDate(index==2?today.addDays(-1):today);appFrom->setDate(index==0?QDate(today.year(),today.month(),1):index==3?today.addDays(-6):appThrough->date());queryApps();});
        auto* appExports=new QHBoxLayout;layout->addLayout(appExports);
        button(appExports,"Export CSV…",[this]{
            QByteArray csv=escapedCsv({"application","application_id","download_bytes","upload_bytes","from","through","interface"}).toUtf8();
            if(!appLoaded||!appResult.error.isEmpty()){save(appsPage,"app-usage.csv",{});return;}
            for(const auto& row:appResult.entities)csv+=escapedCsv({row.name,row.id,QString::number(row.downloaded),QString::number(row.uploaded),appResult.query.from.toString(Qt::ISODate),appResult.query.through.toString(Qt::ISODate),appResult.query.idPrefix.chopped(1)}).toUtf8();
            save(appsPage,"app-usage.csv",csv);
        });
        button(appExports,"Clear saved app usage…",[this]{if(QMessageBox::warning(appsPage,"Clear app history?","Delete all saved app usage? Interface history is kept.",QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes){appsHistory.clear();queryApps();}});appExports->addStretch();
        appSavedState=label(layout,"Loading saved app usage…");appSaved=table(layout,{"Application","Downloaded","Uploaded"});
        label(layout,"App accounting differs from interface / ISP totals. Protected processes, pre-existing or shared sockets, and processes that exit before identification can remain unattributed. Linux tracks socket owners; accepted sockets may be unattributed. VPN encapsulation is counted only on the chosen interface. App bytes never feed interface quotas.");
        QObject::connect(appFrom,&QDateEdit::dateChanged,&owner,[this]{queryApps();});QObject::connect(appThrough,&QDateEdit::dateChanged,&owner,[this]{queryApps();});
        add("Applications",appsPage);refreshApps();
    }
    void refreshApps(){
        appState->setText(apps.status()+(apps.accounting().incomplete()?" Some intervals or attribution were incomplete; rates/totals may be partial.":""));
        appStart->setEnabled(!apps.active());appStop->setEnabled(apps.active());
        const auto& rows=apps.accounting().applications();appLive->setSortingEnabled(false);appLive->setRowCount(int(rows.size()));int row=0;
        for(const auto& [id,value]:rows){cell(appLive,row,0,QString::fromStdString(value.name),QString::fromStdString(value.path));
            numberCell(appLive,row,1,value.rateValid?formatRate(value.downloadBps,false):"—",value.rateValid?value.downloadBps:-1);numberCell(appLive,row,2,value.rateValid?formatRate(value.uploadBps,false):"—",value.rateValid?value.uploadBps:-1);
            numberCell(appLive,row,3,bytes(value.rx),double(value.rx));numberCell(appLive,row,4,bytes(value.tx),double(value.tx));++row;}
        appLive->setSortingEnabled(true);
    }
    void queryApps(){
        appLoaded=false;appSavedState->setText(currentInterface.isEmpty()?"Select an interface to view saved app usage.":"Loading saved app usage…");
        appSaved->setRowCount(0);if(currentInterface.isEmpty())return;
        HistoryQuery query;query.requestId=appRequest=++requests;query.from=appFrom->date();query.through=appThrough->date();
        query.idPrefix=currentInterface+QChar(0x1f);query.includeEntities=true;appsHistory.request(query);
    }
    void renderAppHistory(){
        if(!appResult.error.isEmpty()){appSavedState->setText("App history unavailable: "+appResult.error);return;}
        appSavedState->setText(QString("%1 applications with saved samples. Missing periods are not zero.%2%3").arg(appResult.entities.size())
            .arg(appResult.collectionLoss?" Some collection intervals were lost.":"").arg(appResult.pruned||appResult.entitiesLimited?" Some older or excess records were pruned / grouped.":""));
        appSaved->setSortingEnabled(false);appSaved->setRowCount(int(appResult.entities.size()));int row=0;
        for(const auto& value:appResult.entities){cell(appSaved,row,0,value.name);numberCell(appSaved,row,1,bytes(value.downloaded),double(value.downloaded));numberCell(appSaved,row,2,bytes(value.uploaded),double(value.uploaded));++row;}
        appSaved->setSortingEnabled(true);
    }
    void makeReports(){
        QVBoxLayout* layout;reportPage=page("Usage reports",layout);reportPage->setObjectName("reportsPage");
        label(layout,"Compare recorded interface usage with the preceding calendar range. Download and upload are shown separately; blank days are gaps.");
        auto* range=new QHBoxLayout;layout->addLayout(range);reportFrom=date(QDate::currentDate().addDays(-6));reportThrough=date(QDate::currentDate());range->addWidget(reportFrom);range->addWidget(new QLabel("to"));range->addWidget(reportThrough);
        auto* presets=new QComboBox;presets->addItems({"Last 7 days","This month","Last month","This year"});range->addWidget(presets);
        QObject::connect(presets,&QComboBox::activated,&owner,[this,presets](int index){const auto today=QDate::currentDate();QDate from=today.addDays(-6),through=today;
            if(index==1)from=QDate(today.year(),today.month(),1);
            if(index==2){through=QDate(today.year(),today.month(),1).addDays(-1);from=QDate(through.year(),through.month(),1);}
            if(index==3)from=QDate(today.year(),1,1);
            reportFrom->setDate(from);reportThrough->setDate(through);presets->setCurrentIndex(index);queryReport();});
        reportInterface=new QComboBox;reportInterface->addItem("Selected interfaces over time",QString());layout->addWidget(reportInterface);
        reportSummary=label(layout,"Loading report…");comparison=label(layout,"");chart=new ReportChart;layout->addWidget(chart);
        label(layout,"Blue: download · Green: upload · No bar: no saved samples");
        reportTable=table(layout,{"Day","Downloaded","Uploaded","Measured time"});reportTable->setObjectName("reportDailyTable");
        auto* actions=new QHBoxLayout;layout->addLayout(actions);
        button(actions,"Export HTML report…",[this]{save(reportPage,"netmeter-report.html",reportLoaded&&previousLoaded?reportHtml(reportResult,previousResult):QByteArray(),"HTML (*.html)");});
        button(actions,"Export CSV…",[this]{
            QByteArray csv;if(reportLoaded&&previousLoaded&&reportResult.error.isEmpty()&&previousResult.error.isEmpty()){
                csv=escapedCsv({"range","date","download_bytes","upload_bytes","measured_ms","timezone","interface"}).toUtf8();
                for(const auto* result:{&reportResult,&previousResult})for(const auto& row:result->rows)csv+=escapedCsv({result==&reportResult?"current":"previous",row.period.toString(Qt::ISODate),QString::number(row.downloaded),QString::number(row.uploaded),QString::number(row.measuredMs),QString::fromUtf8(result->query.zone.id()),result->query.interfaceId}).toUtf8();
            }save(reportPage,"netmeter-report.csv",csv);
        });actions->addStretch();
        label(layout,"Coverage counts only valid measured intervals. Missing recording, retention, resets and clock changes can leave gaps. These figures are not an ISP bill.");
        QObject::connect(reportFrom,&QDateEdit::dateChanged,&owner,[this]{queryReport();});QObject::connect(reportThrough,&QDateEdit::dateChanged,&owner,[this]{queryReport();});QObject::connect(reportInterface,&QComboBox::activated,&owner,[this]{queryReport();});
        add("Reports",reportPage);
    }
    void queryReport(){
        reportLoaded=previousLoaded=false;reportSummary->setText("Loading report…");comparison->clear();reportTable->setRowCount(0);chart->result={};chart->update();
        HistoryQuery query;query.requestId=reportRequest=++requests;query.channel=2;query.from=reportFrom->date();query.through=reportThrough->date();query.interfaceId=reportInterface->currentData().toString();
        history.request(query);const auto days=query.from.daysTo(query.through)+1;query.channel=3;query.through=query.from.addDays(-1);query.from=query.from.addDays(-days);history.request(query);
    }
    void renderReports(){
        if(!reportLoaded||!previousLoaded)return;
        if(!reportResult.error.isEmpty()||!previousResult.error.isEmpty()){reportSummary->setText("Report unavailable: "+reportResult.error+previousResult.error);return;}
        const auto sum=summarize(reportResult),before=summarize(previousResult);
        reportSummary->setText(QString("Downloaded %1 · Uploaded %2\n%3 recorded days · %4 measured · Largest recorded day: %5 (%6)%7")
            .arg(bytes(sum.rx),bytes(sum.tx)).arg(sum.recordedDays).arg(elapsed(sum.measuredMs/1000.0),sum.largestDay.isValid()?sum.largestDay.toString(Qt::ISODate):"—",bytes(sum.largestBytes)).arg(sum.saturated?" · Accounting limit reached":""));
        QString change="No saved samples in the previous range";
        if(before.recordedDays){const auto prior=double(before.rx)+double(before.tx),current=double(sum.rx)+double(sum.tx);
            change=QString("Previous range: %1 down / %2 up · %3 recorded days").arg(bytes(before.rx),bytes(before.tx)).arg(before.recordedDays);
            if(prior>0)change+=QString(" · %1% change in recorded bytes").arg((current-prior)*100/prior,0,'f',1);}
        if(reportResult.pruned||reportResult.collectionLoss||before.saturated)change+=" · History has pruned, lost or limited data.";
        comparison->setText(change);chart->result=reportResult;chart->update();
        const auto days=reportResult.query.from.daysTo(reportResult.query.through)+1;reportTable->setRowCount(int(days));int index=0;
        for(auto day=reportResult.query.from;day<=reportResult.query.through;day=day.addDays(1),++index){
            const auto it=std::find_if(reportResult.rows.begin(),reportResult.rows.end(),[day](const auto& row){return row.period==day;});cell(reportTable,index,0,day.toString(Qt::ISODate));
            cell(reportTable,index,1,it==reportResult.rows.end()?"—":bytes(it->downloaded));cell(reportTable,index,2,it==reportResult.rows.end()?"—":bytes(it->uploaded));cell(reportTable,index,3,it==reportResult.rows.end()?"No saved samples":elapsed(it->measuredMs/1000.0));
        }
        updateInterfaces(reportResult.interfaces);
    }
    void updateInterfaces(const std::vector<HistoryInterface>& interfaces){
        for(auto* combo:{reportInterface,quotaInterface}){const auto selected=combo->currentData().toString();QSignalBlocker block(combo);
            for(const auto& item:interfaces)if(combo->findData(item.id)<0 && combo->count()<257)combo->addItem(item.name,item.id);
            combo->setCurrentIndex(std::max(0,combo->findData(selected)));}
    }
    void makeQuota(){
        QVBoxLayout* layout;quotaPage=page("Data plan & quota",layout);quotaPage->setObjectName("quotaPage");
        label(layout,"Estimate your monthly data plan from saved interface usage. A cycle starting on day 29–31 uses the last day in shorter months.");
        auto* form=new QFormLayout;layout->addLayout(form);
        quotaEnabled=new QCheckBox("Enable quota tracking");quotaEnabled->setChecked(settings.value("features/quota/enabled",false).toBool());form->addRow(quotaEnabled);
        quotaLimit=new QDoubleSpinBox;quotaLimit->setRange(0.001,1000000);quotaLimit->setDecimals(3);quotaLimit->setSuffix(" GB (1 GB = 1,000,000,000 bytes)");quotaLimit->setValue(settings.value("features/quota/gb",10).toDouble());form->addRow("Plan limit",quotaLimit);
        cycleDay=new QSpinBox;cycleDay->setRange(1,31);cycleDay->setValue(settings.value("features/quota/day",1).toInt());form->addRow("Cycle starts on day",cycleDay);
        quotaMetric=new QComboBox;quotaMetric->addItems({"Download + upload","Download only","Upload only"});quotaMetric->setCurrentIndex(std::clamp(settings.value("features/quota/metric",0).toInt(),0,2));form->addRow("Count",quotaMetric);
        quotaInterface=new QComboBox;quotaInterface->addItem("Selected interfaces over time",QString());const auto savedId=settings.value("features/quota/interface").toString();if(!savedId.isEmpty()){quotaInterface->addItem(savedId,savedId);quotaInterface->setCurrentIndex(1);}form->addRow("Interface scope",quotaInterface);
        critical=new QSpinBox;critical->setRange(2,100);critical->setSuffix("%");critical->setValue(settings.value("features/quota/critical",100).toInt());
        warning=new QSpinBox;warning->setRange(1,critical->value()-1);warning->setSuffix("%");warning->setValue(settings.value("features/quota/warning",80).toInt());form->addRow("Early warning",warning);form->addRow("Critical warning",critical);
        quotaZone=QTimeZone(settings.value("features/quota/zone",QTimeZone::systemTimeZoneId()).toByteArray());if(!quotaZone.isValid())quotaZone=QTimeZone::systemTimeZone();
        form->addRow("Billing timezone",new QLabel(QString::fromUtf8(quotaZone.id())));
        planId=settings.value("features/quota/plan").toString();if(planId.isEmpty())planId=QUuid::createUuid().toString(QUuid::WithoutBraces);
        quotaFingerprint=quotaIdentity();
        quotaSummary=label(layout,"Quota tracking is off.");quotaProgress=new QProgressBar;quotaProgress->setRange(0,1000);quotaProgress->setFormat("%p% of recorded plan limit");layout->addWidget(quotaProgress);
        quotaCoverage=label(layout,"");label(layout,"Notifications are configured on Alerts. Warnings are saved once per plan/cycle, including across restarts. Changing the plan starts a new warning record.");layout->addStretch();
        const auto changed=[this]{saveQuota();queryQuota();};
        QObject::connect(quotaEnabled,&QCheckBox::toggled,&owner,changed);QObject::connect(quotaLimit,&QDoubleSpinBox::editingFinished,&owner,changed);QObject::connect(cycleDay,&QSpinBox::editingFinished,&owner,changed);QObject::connect(quotaMetric,&QComboBox::activated,&owner,changed);QObject::connect(quotaInterface,&QComboBox::activated,&owner,changed);QObject::connect(warning,&QSpinBox::editingFinished,&owner,changed);
        QObject::connect(critical,&QSpinBox::editingFinished,&owner,[this,changed]{warning->setMaximum(critical->value()-1);changed();});add("Data plan",quotaPage);
    }
    QString quotaIdentity()const{return QStringList{QString::number(quotaLimit->value(),'f',3),QString::number(cycleDay->value()),QString::number(quotaMetric->currentIndex()),quotaInterface->currentData().toString(),QString::number(warning->value()),QString::number(critical->value()),QString::fromUtf8(quotaZone.id())}.join(QChar(0x1f));}
    void saveQuota(){
        const auto identity=quotaIdentity();if(identity!=quotaFingerprint){planId=QUuid::createUuid().toString(QUuid::WithoutBraces);quotaFingerprint=identity;}
        settings.setValue("features/quota/plan",planId);settings.setValue("features/quota/enabled",quotaEnabled->isChecked());settings.setValue("features/quota/gb",quotaLimit->value());
        settings.setValue("features/quota/day",cycleDay->value());settings.setValue("features/quota/metric",quotaMetric->currentIndex());settings.setValue("features/quota/interface",quotaInterface->currentData());settings.setValue("features/quota/warning",warning->value());settings.setValue("features/quota/critical",critical->value());settings.setValue("features/quota/zone",quotaZone.id());settings.sync();
        if(settings.status()!=QSettings::NoError)quotaCoverage->setText("Could not save quota preferences.");
    }
    void queryQuota(){
        if(!quotaEnabled->isChecked()){quotaSummary->setText("Quota tracking is off.");quotaProgress->setValue(0);return;}
        const auto today=QDateTime::currentDateTimeUtc().toTimeZone(quotaZone).date();const auto cycle=billingCycle(today,cycleDay->value());
        HistoryQuery query;query.requestId=quotaRequest=++requests;query.channel=1;query.from=cycle.first;query.through=cycle.second;query.zone=quotaZone;query.interfaceId=quotaInterface->currentData().toString();history.request(query);
    }
    void renderQuota(const HistoryResult& result){
        if(!quotaEnabled->isChecked())return;
        if(!result.error.isEmpty()){quotaSummary->setText("Quota data unavailable: "+result.error);quotaProgress->setValue(0);return;}
        const auto sum=summarize(result);bool saturated=sum.saturated;const auto used=quotaMetric->currentIndex()==1?sum.rx:quotaMetric->currentIndex()==2?sum.tx:addCounter(sum.rx,sum.tx,saturated);
        const auto limit=quint64(std::llround(quotaLimit->value()*1000000000.0));
        if(!sum.recordedDays){quotaSummary->setText("No saved samples in this billing cycle. Usage and remaining allowance are unknown.");quotaProgress->setValue(0);return;}
        const auto percent=double(used)*100/double(limit);
        quotaSummary->setText(QString("%1 – %2\nRecorded usage: %3 of %4 (%5%)\n%6: %7%8").arg(result.query.from.toString(Qt::ISODate),result.query.through.toString(Qt::ISODate),bytes(used),bytes(limit)).arg(percent,0,'f',1)
            .arg(used<=limit?"Remaining based on recorded usage":"Recorded overage",bytes(used<=limit?limit-used:used-limit),saturated?" · Accounting limit reached":""));
        quotaProgress->setValue(int(std::min(1000.0,percent*10)));quotaCoverage->setText(QString("%1 recorded days · %2 measured. Recording gaps / retention can understate plan use.%3").arg(sum.recordedDays).arg(elapsed(sum.measuredMs/1000.0)).arg(result.pruned||result.collectionLoss?" History contains pruned or lost intervals.":""));
        updateInterfaces(result.interfaces);
        const auto key=planId+"_"+result.query.from.toString(Qt::ISODate);auto seen=settings.value("features/quota/warnings").toStringList();
        if(seen.size()>96)seen=seen.mid(seen.size()-96);
        const auto full=key+"_100",early=key+"_warn";
        QString message;
        unsigned delivered=(seen.contains(early)?1U:0U)|(seen.contains(full)?2U:0U);
        const auto crossing=quotaCrossing(used,limit,warning->value(),delivered,critical->value());
        if(crossing==critical->value()){message=QString("Recorded data-plan usage reached the critical threshold: %1% (%2).").arg(percent,0,'f',1).arg(bytes(used));seen<<full;if(!seen.contains(early))seen<<early;}
        else if(crossing){message=QString("Recorded data-plan usage reached the %1% warning (%2).").arg(warning->value()).arg(bytes(used));seen<<early;}
        if(!message.isEmpty()){
            settings.setValue("features/quota/plan",planId);settings.setValue("features/quota/warnings",seen);settings.sync();
            addAlert(message);if(settings.status()!=QSettings::NoError)quotaCoverage->setText("Could not persist quota warning state; warnings may repeat after restart.");
        }
    }
    void makeAlerts(){
        QVBoxLayout* layout;alertsPage=page("Alerts",layout);alertsPage->setObjectName("alertsPage");
        label(layout,"Alerts stay in this local list. Desktop notifications are optional and depend on the operating system and tray.");
        auto* form=new QFormLayout;layout->addLayout(form);notificationEnabled=new QCheckBox("Show desktop notifications");notificationEnabled->setChecked(settings.value("features/alerts/notifications",false).toBool());form->addRow(notificationEnabled);
        const auto rate=[&](const QString& key){auto* value=new QDoubleSpinBox;value->setRange(0,1000000);value->setDecimals(3);value->setSuffix(" MB/s (0 = disabled)");value->setValue(settings.value("features/alerts/"+key,0).toDouble());return value;};
        downThreshold=rate("download");upThreshold=rate("upload");form->addRow("Download at least",downThreshold);form->addRow("Upload at least",upThreshold);
        const auto usage=[&](const QString& key){auto* value=new QDoubleSpinBox;value->setRange(0,1000000);value->setDecimals(3);value->setSuffix(" GB combined (0 = disabled)");value->setValue(settings.value("features/alerts/"+key,0).toDouble());return value;};
        dailyThreshold=usage("daily");monthlyThreshold=usage("monthly");form->addRow("Daily usage threshold",dailyThreshold);form->addRow("Calendar-month threshold",monthlyThreshold);
        sustained=new QSpinBox;sustained->setRange(1,300);sustained->setSuffix(" seconds");sustained->setValue(settings.value("features/alerts/sustained",5).toInt());form->addRow("Sustained for",sustained);
        cooldown=new QSpinBox;cooldown->setRange(60,3600);cooldown->setSuffix(" seconds per alert type");cooldown->setValue(settings.value("features/alerts/cooldown",60).toInt());form->addRow("Cooldown",cooldown);
        disconnectEnabled=new QCheckBox("Alert after 5 seconds without an available interface");disconnectEnabled->setChecked(settings.value("features/alerts/disconnect",false).toBool());form->addRow(disconnectEnabled);
        const auto changed=[this]{saveAlerts();};
        for(auto* value:{downThreshold,upThreshold,dailyThreshold,monthlyThreshold})QObject::connect(value,&QDoubleSpinBox::editingFinished,&owner,changed);
        for(auto* value:{sustained,cooldown})QObject::connect(value,&QSpinBox::editingFinished,&owner,changed);
        QObject::connect(notificationEnabled,&QCheckBox::toggled,&owner,changed);QObject::connect(disconnectEnabled,&QCheckBox::toggled,&owner,changed);
        const auto count=std::clamp(settings.beginReadArray("features/alerts/log"),0,200);
        for(int n=0;n<count;++n){settings.setArrayIndex(n);const auto at=settings.value("utc").toDateTime();const auto text=settings.value("message").toString().left(2048);if(at.isValid())alerts.push_back({at,text});}settings.endArray();
        trafficAlertState=label(layout,"Usage thresholds use local calendar dates and interfaces selected over time.");
        alertTable=table(layout,{"Time","Event"});alertTable->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);alertTable->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);alertTable->setWordWrap(true);
        auto* actions=new QHBoxLayout;layout->addLayout(actions);button(actions,"Export CSV…",[this]{QByteArray csv=escapedCsv({"utc","message"}).toUtf8();for(const auto& entry:alerts)csv+=escapedCsv({entry.first.toUTC().toString(Qt::ISODateWithMs),entry.second}).toUtf8();save(alertsPage,"netmeter-alerts.csv",csv);});
        button(actions,"Clear alert list",[this]{alerts.clear();persistAlerts();renderAlerts();});actions->addStretch();
        label(layout,"Speed alerts use accepted samples, stop accumulating over gaps or pause, and obey the cooldown. Quota warnings are deduplicated by billing cycle; clearing this list does not re-arm them.");
        rules.configure({downThreshold->value()*1000000,upThreshold->value()*1000000,double(sustained->value()),double(cooldown->value()),disconnectEnabled->isChecked()});renderAlerts();add("Alerts",alertsPage);
    }
    void saveAlerts(){
        settings.setValue("features/alerts/notifications",notificationEnabled->isChecked());settings.setValue("features/alerts/download",downThreshold->value());settings.setValue("features/alerts/upload",upThreshold->value());settings.setValue("features/alerts/daily",dailyThreshold->value());settings.setValue("features/alerts/monthly",monthlyThreshold->value());settings.setValue("features/alerts/sustained",sustained->value());settings.setValue("features/alerts/cooldown",cooldown->value());settings.setValue("features/alerts/disconnect",disconnectEnabled->isChecked());settings.sync();
        rules.configure({downThreshold->value()*1000000,upThreshold->value()*1000000,double(sustained->value()),double(cooldown->value()),disconnectEnabled->isChecked()});
        queryTrafficAlerts();
        if(settings.status()!=QSettings::NoError)QMessageBox::warning(alertsPage,"Alert preferences","Could not save alert preferences.");
    }
    void persistAlerts(){settings.beginWriteArray("features/alerts/log",int(alerts.size()));for(int n=0;n<int(alerts.size());++n){settings.setArrayIndex(n);settings.setValue("utc",alerts[n].first);settings.setValue("message",alerts[n].second);}settings.endArray();settings.sync();}
    void queryTrafficAlerts(){
        trafficAlertRequest=++requests;const auto today=QDate::currentDate();HistoryQuery query;query.requestId=trafficAlertRequest;query.channel=4;query.from=query.through=today;
        if(dailyThreshold->value()>0)history.request(query);
        query.channel=5;query.from=QDate(today.year(),today.month(),1);if(monthlyThreshold->value()>0)history.request(query);
    }
    void checkTrafficAlert(const HistoryResult& result){
        if(!result.error.isEmpty()){trafficAlertState->setText("Usage alerts unavailable: "+result.error);return;}
        const bool daily=result.query.channel==4;const auto threshold=daily?dailyThreshold->value():monthlyThreshold->value();if(threshold<=0)return;
        const auto sum=summarize(result);bool saturated=sum.saturated;const auto used=addCounter(sum.rx,sum.tx,saturated);const auto limit=quint64(std::llround(threshold*1000000000));
        if(!sum.recordedDays){trafficAlertState->setText("No saved samples for an enabled usage threshold. Missing usage is unknown.");return;}
        trafficAlertState->setText("Usage thresholds use local dates and recorded interface bytes; gaps can understate usage.");if(used<limit)return;
        const auto key=QString(daily?"day_":"month_")+result.query.from.toString(Qt::ISODate)+"_"+QString::fromUtf8(result.query.zone.id())+"_"+QString::number(limit);
        auto seen=settings.value("features/alerts/usageDelivered").toStringList();if(seen.contains(key))return;if(seen.size()>=96)seen=seen.mid(seen.size()-95);seen<<key;
        settings.setValue("features/alerts/usageDelivered",seen);settings.sync();addAlert(QString("Recorded %1 usage reached %2 (threshold %3).").arg(daily?"daily":"calendar-month",bytes(used),bytes(limit)));
        if(settings.status()!=QSettings::NoError)trafficAlertState->setText("Could not persist usage alert state; this warning may repeat after restart.");
    }
    void renderAlerts(){alertTable->setRowCount(int(alerts.size()));int row=0;for(auto it=alerts.rbegin();it!=alerts.rend();++it,++row){cell(alertTable,row,0,it->first.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"));cell(alertTable,row,1,it->second);}alertTable->resizeRowsToContents();}
    void addAlert(const QString& text){if(alerts.size()==200)alerts.erase(alerts.begin());alerts.push_back({QDateTime::currentDateTimeUtc(),text});persistAlerts();renderAlerts();window.showStatus(text);if(notificationEnabled->isChecked())tray.notify("NetMeter",text);}
    void makeStopwatch(){
        QVBoxLayout* layout;watchPage=page("Traffic stopwatch",layout);watchPage->setObjectName("stopwatchPage");
        label(layout,"Measure a task independently of the main session. Only complete, valid intervals after Start / Resume count toward bytes.");watchSummary=label(layout,"");auto font=watchSummary->font();font.setPointSizeF(font.pointSizeF()*1.3);watchSummary->setFont(font);
        auto* actions=new QHBoxLayout;layout->addLayout(actions);watchStart=button(actions,"Start / Resume",[this]{stopwatch.start(Clock::now());refreshWatch();});watchPause=button(actions,"Pause",[this]{stopwatch.pause(Clock::now());refreshWatch();});
        button(actions,"Lap",[this]{stopwatch.lap(Clock::now());refreshWatch();});button(actions,"Reset",[this]{stopwatch.reset();refreshWatch();});
        button(actions,"Export CSV…",[this]{QByteArray csv=escapedCsv({"reading","elapsed_seconds","measured_seconds","download_bytes","upload_bytes"}).toUtf8();int n=0;
            const auto append=[&](const QString& name,const StopwatchReading& row){csv+=escapedCsv({name,QString::number(row.elapsed,'f',3),QString::number(row.measured,'f',3),QString::number(row.rx),QString::number(row.tx)}).toUtf8();};
            append("current",stopwatch.reading(Clock::now()));for(const auto& row:stopwatch.laps())append(QString("lap_%1").arg(++n),row);save(watchPage,"netmeter-stopwatch.csv",csv);});
        laps=table(layout,{"Lap","Elapsed","Measured","Downloaded","Uploaded"});
        label(layout,"Elapsed time continues while the stopwatch is running, including network gaps and main-monitor pause. Measured time excludes those gaps. Up to 32 cumulative laps are kept. Stopwatch state resets when NetMeter exits.");layout->addStretch();add("Stopwatch",watchPage);refreshWatch();
    }
    void refreshWatch(){const auto row=stopwatch.reading(Clock::now());watchSummary->setText(QString("%1 · %2 elapsed\n%3 downloaded · %4 uploaded\n%5 measured · %6% coverage%7\nMeasured averages: %8 down · %9 up").arg(stopwatch.running()?"Running":"Stopped / paused",elapsed(row.elapsed),bytes(row.rx),bytes(row.tx),elapsed(row.measured)).arg(row.elapsed>0?std::min(100.0,row.measured*100/row.elapsed):0,0,'f',1).arg(row.saturated?" · Accounting limit reached":"").arg(row.measured>0?formatRate(double(row.rx)/row.measured):"—",row.measured>0?formatRate(double(row.tx)/row.measured):"—"));
        watchStart->setEnabled(!stopwatch.running());watchPause->setEnabled(stopwatch.running());laps->setRowCount(int(stopwatch.laps().size()));int n=0;for(const auto& lap:stopwatch.laps()){cell(laps,n,0,QString::number(n+1));cell(laps,n,1,elapsed(lap.elapsed));cell(laps,n,2,elapsed(lap.measured));cell(laps,n,3,bytes(lap.rx));cell(laps,n,4,bytes(lap.tx));++n;}}
    void receive(const MonitorUpdate& update){
        latest=update;stopwatch.receive(update.sample);
        for(const auto alert:rules.receive(update.sample,Clock::now()))addAlert(alert==TrafficAlert::Download?"Sustained download speed threshold reached.":alert==TrafficAlert::Upload?"Sustained upload speed threshold reached.":"No monitored interface has been available for at least 5 seconds.");
        const auto id=QString::fromStdString(update.sample.adapterId);quint32 index=0;
        for(const auto& adapter:update.adapters)if(adapter.id==update.sample.adapterId && adapter.up)index=adapter.index;
        const bool stopped=paused || update.sample.state==SampleState::Paused || update.sample.state==SampleState::Gap || update.sample.state==SampleState::Error || update.sample.state==SampleState::CounterReset;
        apps.configure(id,index,stopped);
        appScope->setText("Selected interface: "+QString::fromStdString(update.adapterName)+(stopped?" · Paused / discontinuity":""));
        if(currentInterface!=id){currentInterface=id;queryApps();}refreshWatch();
    }
};
FeaturePages::FeaturePages(StatisticsWindow& window,HistoryService& history,HistoryService& appsHistory,QSettings& settings,TrayController& tray)
    :QObject(&window),factory_([this,&window,&history,&appsHistory,&settings,&tray]{return std::make_unique<State>(*this,window,history,appsHistory,settings,tray);}){
    window.installEventFilter(this);
    const bool background=settings.value("features/quota/enabled",false).toBool() || settings.value("features/alerts/disconnect",false).toBool();
    bool thresholds=false;
    for(const auto* key:{"download","upload","daily","monthly"})thresholds=thresholds || settings.value(QString("features/alerts/")+key,0).toDouble()>0;
    if(background||thresholds)initialize();
}
FeaturePages::~FeaturePages()=default;
void FeaturePages::initialize(){
    if(state_)return;
    state_=factory_();factory_={};state_->paused=paused_;
    if(latest_){state_->receive(*latest_);latest_.reset();}
}
bool FeaturePages::eventFilter(QObject* watched,QEvent* event){if(event->type()==QEvent::Show)initialize();return QObject::eventFilter(watched,event);}
void FeaturePages::receive(const MonitorUpdate& update){if(state_)state_->receive(update);else latest_=update;}
void FeaturePages::setPaused(bool paused){paused_=paused;if(state_){state_->paused=paused;state_->receive(state_->latest);}}
void FeaturePages::stop(){if(state_)state_->apps.stop();}
}
