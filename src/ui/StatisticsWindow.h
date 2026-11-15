#pragma once
#include "core/NetworkTypes.h"
#include "storage/Settings.h"
#include <QDateTime>
#include <QMainWindow>
#include <deque>
#include <optional>

class QAction;
class QComboBox;
class QLabel;
class QListWidget;
class QProgressBar;
class QStackedWidget;
class QTableWidget;
namespace netmeter {
class TrafficGraph;
class HistoryPage;
class StatisticsWindow : public QMainWindow {
    Q_OBJECT
public:
    enum class Section { Overview, Interfaces, RecentActivity, History, Applications, Reports, Quota, Alerts, Stopwatch };
    explicit StatisticsWindow(QWidget* parent = nullptr);
    void selectSection(Section section);
    void receive(const MonitorUpdate& update);
    void applyPreferences(const AppSettings& settings, bool paused, bool trayAvailable);
    void restoreWindowGeometry(const QByteArray& geometry, QSize fallbackSize = QSize(960, 650));
    QByteArray csvSnapshot() const;
    std::size_t activityCount() const { return activity_.size(); }
    HistoryPage* historyPage() const { return history_; }
    void addSection(const QString& name, QWidget* page);
    void showStatus(const QString& text);
signals:
    void resetRequested();
    void settingsRequested();
    void showMeterRequested();
    void adapterRequested(const QString& id);
    void unitsRequested(bool bits);
    void pauseRequested(bool paused);
    void clickThroughRequested(bool enabled);
    void exitRequested();
protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;
private:
    struct ActivityEntry { QDateTime time; TrafficSample sample; std::string adapterName; };
    void refresh();
    void refreshTables();
    void refreshAdapterSelector();
    void exportCsv();
    void resetSession();
    void fitToAvailableScreen();
    AppSettings settings_;
    MonitorUpdate latest_;
    bool hasUpdate_ = false;
    bool paused_ = false;
    std::optional<TimePoint> recorded_;
    std::deque<ActivityEntry> activity_;
    QLabel* status_;
    QLabel* downloaded_;
    QLabel* uploaded_;
    QLabel* combined_;
    QLabel* currentDownload_;
    QLabel* currentUpload_;
    QLabel* averageDownload_;
    QLabel* averageUpload_;
    QLabel* peakDownload_;
    QLabel* peakUpload_;
    QLabel* elapsed_;
    QLabel* measured_;
    QLabel* sampleCount_;
    QLabel* coverageText_;
    QLabel* breakdownNote_;
    QProgressBar* coverage_;
    QComboBox* adapters_;
    QComboBox* units_;
    QListWidget* navigation_;
    QStackedWidget* pages_;
    QTableWidget* interfaces_;
    QTableWidget* systemCounters_;
    QTableWidget* activityTable_;
    TrafficGraph* graph_;
    QAction* pauseAction_;
    QAction* clickThroughAction_;
    HistoryPage* history_;
};
} // namespace netmeter
