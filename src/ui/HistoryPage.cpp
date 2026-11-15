#include "HistoryPage.h"
#include "core/UnitFormatter.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>
#include <map>

namespace netmeter {
namespace {
QString field(QString text) {
    if (!text.trimmed().isEmpty() && QStringLiteral("=+-@").contains(text.trimmed().front())) text.prepend('\'');
    text.replace('"', "\"\""); return '"' + text + '"';
}
QString periodText(QDate date, bool monthly, bool weekly=false) { return (weekly&&!monthly?QString("Week of "):QString())+date.toString(monthly ? "yyyy-MM" : "yyyy-MM-dd"); }
std::vector<QDate> periods(const HistoryQuery& query) {
    std::vector<QDate> result;
    if (!query.from.isValid() || query.from > query.through || query.from.daysTo(query.through) > 1095) return result;
    auto date = query.monthly ? QDate(query.from.year(), query.from.month(), 1) : query.from;
    if(query.weekly&&!query.monthly)date=date.addDays(1-date.dayOfWeek());
    while (date <= query.through) { result.push_back(date); date = query.monthly ? date.addMonths(1) : date.addDays(query.weekly?7:1); }
    return result;
}
QString coverage(const HistoryRow& row, const HistoryQuery& query) {
    if (row.clockAdjusted) return "Clock adjusted";
    const auto first = std::max(row.period, query.from);
    const auto next = query.monthly ? row.period.addMonths(1) : row.period.addDays(query.weekly?7:1);
    const auto last = std::min(next, query.through.addDays(1));
    const auto milliseconds = first.startOfDay(query.zone).msecsTo(last.startOfDay(query.zone));
    return milliseconds > 0 ? QString::number(std::clamp(100.0 * row.measuredMs / milliseconds, 0.0, 100.0), 'f', 2) + "%" : QStringLiteral("—");
}
}
class HistoryChart : public QWidget {
public:
    explicit HistoryChart(QWidget* parent) : QWidget(parent) {
        setMinimumHeight(100); setMouseTracking(true); setAccessibleName("Recorded download and upload by calendar period");
    }
    void setResult(HistoryResult result) { result_ = std::move(result); update(); }
    void setColors(QColor down, QColor up) { down_ = std::move(down); up_ = std::move(up); update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this); const auto text = QApplication::palette().color(QPalette::Text);
        const QRectF plot = QRectF(rect()).adjusted(2, 22, -2, -20);
        painter.setPen(text); painter.drawText(QRectF(0, 0, width(), 20), "Download / Upload · recorded traffic");
        auto grid = text; grid.setAlpha(40); painter.setPen(grid);
        for (int i = 0; i <= 3; ++i) painter.drawLine(QPointF(plot.left(), plot.top() + i * plot.height() / 3), QPointF(plot.right(), plot.top() + i * plot.height() / 3));
        const auto dates = periods(result_.query);
        if (dates.empty()) return;
        std::map<QDate, HistoryRow> rows;
        double maximum = 1;
        for (const auto& row : result_.rows) { rows[row.period] = row; maximum = std::max(maximum, static_cast<double>(row.downloaded) + static_cast<double>(row.uploaded)); }
        const double span = plot.width() / static_cast<double>(dates.size());
        for (std::size_t i = 0; i < dates.size(); ++i) {
            const auto found = rows.find(dates[i]);
            if (found == rows.end()) continue;
            const auto& row = found->second;
            const double rx = row.downloaded * plot.height() / maximum, tx = row.uploaded * plot.height() / maximum;
            const double x = plot.left() + i * span + span * 0.12;
            painter.fillRect(QRectF(x, plot.bottom() - rx, std::max(0.5, span * 0.76), rx), down_);
            painter.fillRect(QRectF(x, plot.bottom() - rx - tx, std::max(0.5, span * 0.76), tx), up_);
            if (!row.downloaded && !row.uploaded) painter.fillRect(QRectF(x, plot.bottom() - 2, std::max(0.5, span * 0.76), 2), down_);
        }
        painter.setPen(text);
        painter.drawText(QRectF(0, height() - 18, width(), 18), Qt::AlignLeft, periodText(dates.front(), result_.query.monthly, result_.query.weekly));
        painter.drawText(QRectF(0, height() - 18, width(), 18), Qt::AlignRight, periodText(dates.back(), result_.query.monthly, result_.query.weekly));
        painter.drawText(QRectF(0, 0, width(), 20), Qt::AlignRight, formatBytes(maximum));
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        const auto dates = periods(result_.query);
        if (dates.empty() || width() <= 4) return;
        const auto index = std::clamp(static_cast<int>((event->position().x() - 2) * dates.size() / (width() - 4)), 0, static_cast<int>(dates.size()) - 1);
        QString text = periodText(dates[index], result_.query.monthly, result_.query.weekly) + " · No saved samples";
        for (const auto& row : result_.rows) if (row.period == dates[index]) {
            text = periodText(row.period, result_.query.monthly, result_.query.weekly) + "\nDownload: " + formatBytes(static_cast<double>(row.downloaded))
                 + "\nUpload: " + formatBytes(static_cast<double>(row.uploaded)); break;
        }
        QToolTip::showText(event->globalPosition().toPoint(), text, this);
    }
private:
    HistoryResult result_;
    QColor down_{"#55B6F7"}, up_{"#66D6A3"};
};
HistoryPage::HistoryPage(QWidget* parent) : QWidget(parent) {
    qRegisterMetaType<HistoryQuery>();
    setObjectName("historyPage");
    auto* layout = new QVBoxLayout(this); layout->setContentsMargins(22, 18, 22, 16); layout->setSpacing(8);
    auto* heading = new QHBoxLayout;
    auto* title = new QLabel("Saved usage", this); auto font = title->font(); font.setPointSizeF(font.pointSizeF() * 1.65); font.setBold(true); title->setFont(font);
    heading->addWidget(title); heading->addStretch();
    auto* exportButton = new QPushButton("Export history CSV…", this); exportButton->setObjectName("historyExport");
    connect(exportButton, &QPushButton::clicked, this, &HistoryPage::exportCsv); heading->addWidget(exportButton); layout->addLayout(heading);
    auto* controls = new QHBoxLayout;
    from_ = new QDateEdit(QDate::currentDate().addDays(-29), this); through_ = new QDateEdit(QDate::currentDate(), this);
    from_->setObjectName("historyFrom"); through_->setObjectName("historyThrough");
    for (auto* date : {from_, through_}) { date->setCalendarPopup(true); date->setDisplayFormat("yyyy-MM-dd"); date->setMaximumWidth(155); }
    from_->setAccessibleName("History start date"); through_->setAccessibleName("History end date");
    queryTimer_ = new QTimer(this); queryTimer_->setSingleShot(true); queryTimer_->setInterval(200);
    connect(queryTimer_, &QTimer::timeout, this, &HistoryPage::reload);
    for (auto* date : {from_, through_}) connect(date, &QDateEdit::dateChanged, this, [this] { loading_ = true; queryTimer_->start(); });
    grouping_ = new QComboBox(this); grouping_->setObjectName("historyGrouping"); grouping_->addItems({"Daily", "Monthly", "Weekly (Mon–Sun)"}); grouping_->setAccessibleName("History grouping");
    controls->addWidget(from_); auto* to = new QLabel("to", this); to->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    controls->addWidget(to); controls->addWidget(through_); controls->addWidget(grouping_);
    auto* refresh = new QPushButton("Apply / refresh", this); connect(refresh, &QPushButton::clicked, this, &HistoryPage::reload); controls->addWidget(refresh);
    layout->addLayout(controls);
    interfaces_ = new QComboBox(this); interfaces_->setObjectName("historyInterface"); interfaces_->addItem("All recorded interfaces · selected one at a time", QString());
    interfaces_->setAccessibleName("Saved interface filter"); layout->addWidget(interfaces_);
    connect(grouping_, &QComboBox::currentIndexChanged, this, &HistoryPage::reload);
    connect(interfaces_, &QComboBox::currentIndexChanged, this, &HistoryPage::reload);
    state_ = new QLabel("Opening local history…", this); state_->setObjectName("historyStatus"); state_->setWordWrap(true); layout->addWidget(state_);
    summary_ = new QLabel("No saved data loaded", this); summary_->setObjectName("historySummary"); summary_->setTextInteractionFlags(Qt::TextSelectableByMouse); layout->addWidget(summary_);
    chart_ = new HistoryChart(this); layout->addWidget(chart_);
    table_ = new QTableWidget(0, 6, this); table_->setObjectName("historyTable");
    table_->setMinimumHeight(100);
    table_->setHorizontalHeaderLabels({"Period", "Downloaded", "Uploaded", "Combined", "Measured", "Coverage"});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers); table_->setAlternatingRowColors(true); table_->setShowGrid(false); table_->verticalHeader()->hide();
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    layout->addWidget(table_, 1);
    auto* preferences = new QHBoxLayout;
    enabled_ = new QCheckBox("Record history locally", this); enabled_->setObjectName("historyEnabled"); enabled_->setChecked(true);
    retention_ = new QSpinBox(this); retention_->setObjectName("historyRetention"); retention_->setRange(30, 1095); retention_->setValue(365); retention_->setSuffix(" days"); retention_->setAccessibleName("History retention");
    preferences->addWidget(enabled_); preferences->addStretch(); preferences->addWidget(new QLabel("Keep", this)); preferences->addWidget(retention_);
    auto* clear = new QPushButton("Clear saved history…", this); clear->setObjectName("historyClear"); preferences->addWidget(clear);
    connect(clear, &QPushButton::clicked, this, &HistoryPage::clearHistory);
    connect(enabled_, &QCheckBox::toggled, this, [this] { emit preferencesRequested(enabled_->isChecked(), retention_->value()); });
    // Editing retention takes effect only after the complete value is entered.
    connect(retention_, &QSpinBox::editingFinished, this, [this] { emit preferencesRequested(enabled_->isChecked(), retention_->value()); });
    layout->addLayout(preferences);
    notice_ = new QLabel(this); notice_->setObjectName("historyNotice"); notice_->setWordWrap(true); notice_->setProperty("muted", true); layout->addWidget(notice_);
    notice_->setText("Only traffic recorded while NetMeter and history recording are active is included. Missing periods are not measured zero usage.");
    auto* timer = new QTimer(this); timer->setInterval(30000); connect(timer, &QTimer::timeout, this, [this] { if (isVisible()) reload(); }); timer->start();
}
void HistoryPage::setPreferences(bool enabled, int retention) {
    const QSignalBlocker a(enabled_), b(retention_); enabled_->setChecked(enabled); retention_->setValue(retention);
}
void HistoryPage::setSeriesColors(QColor download, QColor upload) { chart_->setColors(std::move(download), std::move(upload)); }
void HistoryPage::setStatus(const HistoryStatus& status) {
    const bool changed = status.lastSavedUtcMs != lastSaved_;
    lastSaved_ = status.lastSavedUtcMs;
    QString text;
    if (!status.error.isEmpty()) text = (status.clearing ? "History clear failed; recording is paused: " : "History is not saving: ") + status.error;
    else if (status.clearing) text = "Clearing saved history…";
    else if (!status.ready) text = "Opening local history…";
    else text = status.enabled ? "Recording locally" : "History recording is off";
    if (status.dropped) text += QString(" · %1 intervals were not saved while storage was unavailable.").arg(status.dropped);
    if (status.lastSavedUtcMs) text += " · Saved through " + QDateTime::fromMSecsSinceEpoch(status.lastSavedUtcMs).toLocalTime().toString("yyyy-MM-dd HH:mm:ss");
    state_->setText(text); state_->setToolTip(text);
    if (!status.clearing && isVisible() && (!received_ || changed)) reload();
}
void HistoryPage::reload() {
    queryTimer_->stop(); loading_ = true;
    HistoryQuery query;
    query.requestId = ++requested_; query.from = from_->date(); query.through = through_->date();
    query.monthly = grouping_->currentIndex() == 1; query.interfaceId = interfaces_->currentData().toString();
    query.weekly = grouping_->currentIndex() == 2;
    query.zone = QTimeZone::systemTimeZone();
    emit queryRequested(query);
}
void HistoryPage::setMonthly(bool monthly) { grouping_->setCurrentIndex(monthly ? 1 : 0); }
void HistoryPage::receive(const HistoryResult& result) {
    if (result.query.channel != 0 || result.query.requestId != requested_) return;
    received_ = true; loading_ = false; result_ = result;
    if (!result.error.isEmpty()) {
        table_->setRowCount(0); chart_->setResult({}); summary_->setText("History unavailable for this query");
        notice_->setText("Could not load complete history: " + result.error); return;
    }
    const auto selected = interfaces_->currentData().toString();
    {
        const QSignalBlocker block(interfaces_); interfaces_->clear();
        interfaces_->addItem("All recorded interfaces · selected one at a time", QString());
        for (const auto& item : result.interfaces) interfaces_->addItem(item.name.isEmpty() ? item.id : item.name, item.id);
        auto index = interfaces_->findData(selected);
        if (index < 0) { interfaces_->addItem("Previously selected interface", selected); index = interfaces_->count() - 1; }
        interfaces_->setCurrentIndex(index);
    }
    std::map<QDate, HistoryRow> rows;
    double totalRx = 0, totalTx = 0; bool warning = false;
    for (const auto& row : result.rows) { rows[row.period] = row; totalRx += row.downloaded; totalTx += row.uploaded; warning = warning || row.clockAdjusted || row.saturated; }
    auto dates = periods(result.query); std::reverse(dates.begin(), dates.end());
    table_->setRowCount(static_cast<int>(dates.size()));
    for (int i = 0; i < static_cast<int>(dates.size()); ++i) {
        const auto found = rows.find(dates[i]); const bool present = found != rows.end();
        const auto row = present ? found->second : HistoryRow();
        const QStringList values{periodText(dates[i], result.query.monthly, result.query.weekly), present ? formatBytes(static_cast<double>(row.downloaded)) : QStringLiteral("—"),
            present ? formatBytes(static_cast<double>(row.uploaded)) : QStringLiteral("—"),
            present ? formatBytes(static_cast<double>(row.downloaded) + static_cast<double>(row.uploaded)) : QStringLiteral("—"),
            present ? QString::number(row.measuredMs / 1000.0, 'f', 1) + " s" : "No saved samples", present ? coverage(row, result.query) : QStringLiteral("—")};
        for (int column = 0; column < values.size(); ++column) {
            auto* item = table_->item(i, column); if (!item) { item = new QTableWidgetItem; table_->setItem(i, column, item); }
            item->setText(values[column]); item->setToolTip(row.saturated ? "Integer accounting limit reached; values are capped." : values[column]);
            if (column) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        }
    }
    summary_->setText("Downloaded " + formatBytes(totalRx) + "    Uploaded " + formatBytes(totalTx) + "    Combined " + formatBytes(totalRx + totalTx));
    QString text = "Dates use " + QString::fromUtf8(result.query.zone.id()) + ". Missing periods are not measured zero. Midnight-crossing intervals are split proportionally.";
    if (warning) text += " Clock adjustments or capped values affect the selected data; inspect coverage/tooltips.";
    if (result.pruned) text += " Older history has been removed by retention or storage limits.";
    if (result.collectionLoss) text += " Some intervals could not be saved during a storage failure; totals are incomplete.";
    notice_->setText(text); chart_->setResult(result);
}
QByteArray HistoryPage::csvSnapshot() const {
    if (!received_ || loading_ || !result_.error.isEmpty()) return {};
    QByteArray csv;
    const auto append = [&](const QStringList& fields) {
        QStringList quoted; for (const auto& value : fields) quoted.append(field(value)); csv += quoted.join(',').toUtf8() + "\r\n";
    };
    append({"Period", "Timezone", "Interface ID (blank = selected interfaces over time)", "Downloaded bytes", "Uploaded bytes", "Measured seconds", "Coverage", "Clock adjusted", "Capped"});
    std::map<QDate, HistoryRow> rows; for (const auto& row : result_.rows) rows[row.period] = row;
    for (auto date : periods(result_.query)) {
        const auto found = rows.find(date);
        if (found == rows.end()) append({periodText(date, result_.query.monthly, result_.query.weekly), QString::fromUtf8(result_.query.zone.id()), result_.query.interfaceId, {}, {}, {}, "Not recorded", {}, {}});
        else {
            const auto& row = found->second;
            append({periodText(date, result_.query.monthly, result_.query.weekly), QString::fromUtf8(result_.query.zone.id()), result_.query.interfaceId,
                    QString::number(row.downloaded), QString::number(row.uploaded), QString::number(row.measuredMs / 1000.0, 'f', 3),
                    coverage(row, result_.query), row.clockAdjusted ? "Yes" : "No", row.saturated ? "Yes" : "No"});
        }
    }
    return csv;
}
void HistoryPage::exportCsv() {
    const auto content = csvSnapshot();
    if (content.isEmpty()) { QMessageBox::warning(this, "History export", "Load history successfully before exporting."); return; }
    const auto path = QFileDialog::getSaveFileName(this, "Export saved history", "NetMeter-history.csv", "CSV files (*.csv)");
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit())
        QMessageBox::warning(this, "History export", "Could not save the history CSV. Check the destination and available space.");
}
void HistoryPage::clearHistory() {
    if (QMessageBox::warning(this, "Clear saved history?", "Permanently delete all saved usage history? Current-session statistics are kept. Recording resumes with the next complete interval.",
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
    received_ = false; table_->setRowCount(0); result_ = {}; chart_->setResult({}); emit clearRequested(); reload();
}
void HistoryPage::showEvent(QShowEvent* event) { QWidget::showEvent(event); reload(); }
} // namespace netmeter
