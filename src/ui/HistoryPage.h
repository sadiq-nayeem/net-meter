#pragma once
#include "storage/HistoryTypes.h"
#include <QWidget>
#include <QColor>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QSpinBox;
class QTableWidget;
class QShowEvent;
class QTimer;
namespace netmeter {
class HistoryChart;
class HistoryPage : public QWidget {
    Q_OBJECT
public:
    explicit HistoryPage(QWidget* parent = nullptr);
    void receive(const HistoryResult& result);
    void setStatus(const HistoryStatus& status);
    void setPreferences(bool enabled, int retentionDays);
    void setSeriesColors(QColor download, QColor upload);
    QByteArray csvSnapshot() const;
    void reload();
    void setMonthly(bool monthly);
signals:
    void queryRequested(netmeter::HistoryQuery query);
    void preferencesRequested(bool enabled, int retentionDays);
    void clearRequested();
protected:
    void showEvent(QShowEvent* event) override;
private:
    void exportCsv();
    void clearHistory();
    QDateEdit* from_;
    QDateEdit* through_;
    QComboBox* grouping_;
    QComboBox* interfaces_;
    QCheckBox* enabled_;
    QSpinBox* retention_;
    QLabel* state_;
    QLabel* summary_;
    QLabel* notice_;
    QTableWidget* table_;
    HistoryChart* chart_;
    HistoryResult result_;
    quint64 requested_ = 0;
    bool received_ = false;
    bool loading_ = false;
    QTimer* queryTimer_;
    qint64 lastSaved_ = 0;
};
} // namespace netmeter
