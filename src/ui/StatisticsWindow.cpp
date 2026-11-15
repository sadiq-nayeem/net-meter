#include "StatisticsWindow.h"
#include "HistoryPage.h"
#include "TrafficGraph.h"
#include "core/UnitFormatter.h"
#include "platform/DesktopIntegration.h"
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QScreen>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolBar>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace netmeter {
namespace {
QString duration(double value) {
    const auto seconds = static_cast<qint64>(std::max(0.0, value));
    return QString("%1:%2:%3").arg(seconds / 3600).arg((seconds / 60) % 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0'));
}
QString average(std::uint64_t bytes, double seconds, bool bits) {
    return seconds > 0 ? formatRate(static_cast<double>(bytes) / seconds, bits) : QStringLiteral("—");
}
QLabel* selectable(const QString& name, QWidget* parent) {
    auto* label = new QLabel("—", parent);
    label->setObjectName(name);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}
QTableWidget* table(const QString& name, const QStringList& columns, QWidget* parent) {
    auto* widget = new QTableWidget(0, columns.size(), parent);
    widget->setObjectName(name);
    widget->setHorizontalHeaderLabels(columns);
    widget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    widget->setSelectionBehavior(QAbstractItemView::SelectRows);
    widget->setAlternatingRowColors(true);
    widget->setShowGrid(false);
    widget->verticalHeader()->hide();
    widget->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    widget->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    return widget;
}
void cell(QTableWidget* table, int row, int column, const QString& text, const QString& tooltip = {}) {
    auto* item = table->item(row, column);
    if (!item) { item = new QTableWidgetItem; table->setItem(row, column, item); }
    if (item->text() != text) item->setText(text);
    const auto fullTooltip = tooltip.isEmpty() ? text : text + "\n" + tooltip;
    if (item->toolTip() != fullTooltip) item->setToolTip(fullTooltip);
    const auto alignment = Qt::AlignRight | Qt::AlignVCenter;
    if (column > 0 && item->textAlignment() != static_cast<int>(alignment)) item->setTextAlignment(alignment);
}
QString csvField(QString text) {
    const auto trimmed = text.trimmed();
    if (!trimmed.isEmpty() && QStringLiteral("=+-@").contains(trimmed.front())) text.prepend('\'');
    text.replace('"', "\"\"");
    return '"' + text + '"';
}
} // namespace

StatisticsWindow::StatisticsWindow(QWidget* parent) : QMainWindow(parent) {
    setObjectName("statisticsWindow");
    setWindowTitle("NetMeter — Statistics");
    setWindowFlags(Qt::Window);
    resize(960, 650);
    setMinimumSize(760, 420);
    auto* file = menuBar()->addMenu("&File");
    file->addAction("Export session CSV…", QKeySequence("Ctrl+E"), this, &StatisticsWindow::exportCsv);
    file->addAction("Reset session…", this, &StatisticsWindow::resetSession);
    file->addSeparator();
    file->addAction("Close statistics", QKeySequence::Close, this, &QWidget::close);
    auto* exit = file->addAction("Exit NetMeter", QKeySequence::Quit, this, &StatisticsWindow::exitRequested);
    exit->setObjectName("statisticsExit");
    auto* view = menuBar()->addMenu("&View");
    view->addAction("Overview", this, [this] { selectSection(Section::Overview); });
    view->addAction("Interfaces", this, [this] { selectSection(Section::Interfaces); });
    view->addAction("Recent activity", this, [this] { selectSection(Section::RecentActivity); });
    view->addAction("Saved history", this, [this] { selectSection(Section::History); });
    view->addSeparator();
    view->addAction("Show interactive meter", this, &StatisticsWindow::showMeterRequested);
    clickThroughAction_ = view->addAction("Click-through meter");
    clickThroughAction_->setObjectName("statisticsClickThrough");
    clickThroughAction_->setCheckable(true);
    connect(clickThroughAction_, &QAction::triggered, this, &StatisticsWindow::clickThroughRequested);

    auto* toolbar = addToolBar("Monitoring");
    toolbar->setMovable(false);
    adapters_ = new QComboBox(toolbar);
    adapters_->setObjectName("statisticsAdapter");
    adapters_->setMinimumContentsLength(22);
    adapters_->setMaximumWidth(340);
    adapters_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    adapters_->setAccessibleName("Monitored interface");
    toolbar->addWidget(adapters_);
    connect(adapters_, &QComboBox::activated, this, [this](int index) { emit adapterRequested(adapters_->itemData(index).toString()); });
    toolbar->addSeparator();
    pauseAction_ = toolbar->addAction("Pause monitoring");
    pauseAction_->setCheckable(true);
    pauseAction_->setObjectName("statisticsPause");
    connect(pauseAction_, &QAction::triggered, this, &StatisticsWindow::pauseRequested);
    toolbar->addAction("Show meter", this, &StatisticsWindow::showMeterRequested);
    toolbar->addAction("Settings", this, &StatisticsWindow::settingsRequested);
    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    units_ = new QComboBox(toolbar);
    units_->addItems({"Bytes/s", "Bits/s"});
    units_->setAccessibleName("Rate units");
    toolbar->addWidget(units_);
    connect(units_, &QComboBox::activated, this, [this](int index) { emit unitsRequested(index == 1); });

    auto* central = new QWidget(this);
    auto* shell = new QHBoxLayout(central);
    shell->setContentsMargins(0, 0, 0, 0);
    shell->setSpacing(0);
    auto* rail = new QFrame(central);
    rail->setObjectName("navigationRail");
    rail->setFixedWidth(150);
    auto* railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(12, 20, 12, 16);
    auto* brand = new QLabel("NetMeter", rail);
    auto brandFont = font(); brandFont.setPointSizeF(brandFont.pointSizeF() * 1.4); brandFont.setBold(true);
    brand->setFont(brandFont);
    railLayout->addWidget(brand);
    auto* subtitle = new QLabel("Statistics", rail); subtitle->setProperty("muted", true);
    railLayout->addWidget(subtitle);
    railLayout->addSpacing(22);
    navigation_ = new QListWidget(rail);
    navigation_->setObjectName("statisticsNavigation");
    navigation_->addItems({"Overview", "Interfaces", "Recent activity", "Saved history"});
    navigation_->setSpacing(3);
    railLayout->addWidget(navigation_, 1);
    auto* scope = new QLabel("Session views reset on exit.\nSaved history stays.", rail);
    scope->setWordWrap(true); scope->setProperty("muted", true);
    railLayout->addWidget(scope);
    shell->addWidget(rail);
    pages_ = new QStackedWidget(central);
    shell->addWidget(pages_, 1);
    setCentralWidget(central);

    auto* overview = new QWidget(pages_);
    auto* overviewLayout = new QVBoxLayout(overview);
    overviewLayout->setContentsMargins(22, 18, 22, 16);
    overviewLayout->setSpacing(12);
    auto* heading = new QHBoxLayout;
    auto* title = new QLabel("Current session", overview);
    auto titleFont = font(); titleFont.setPointSizeF(titleFont.pointSizeF() * 1.65); titleFont.setBold(true);
    title->setFont(titleFont);
    heading->addWidget(title); heading->addStretch();
    auto* exportButton = new QPushButton("Export CSV…", overview);
    connect(exportButton, &QPushButton::clicked, this, &StatisticsWindow::exportCsv);
    heading->addWidget(exportButton);
    overviewLayout->addLayout(heading);
    status_ = new QLabel("Waiting for network samples", overview);
    status_->setProperty("muted", true);
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    overviewLayout->addWidget(status_);
    auto* totals = new QHBoxLayout;
    const auto metric = [&](const QString& caption, const QString& name) {
        auto* frame = new QFrame(overview); frame->setObjectName("metricPanel");
        auto* layout = new QVBoxLayout(frame); layout->setContentsMargins(14, 10, 14, 12);
        auto* label = new QLabel(caption, frame); label->setProperty("muted", true);
        auto* value = selectable(name, frame);
        auto valueFont = font(); valueFont.setPointSizeF(valueFont.pointSizeF() * 2); valueFont.setWeight(QFont::DemiBold);
        value->setFont(valueFont);
        layout->addWidget(label); layout->addWidget(value);
        totals->addWidget(frame, 1);
        return value;
    };
    downloaded_ = metric("Downloaded", "sessionDownloaded");
    uploaded_ = metric("Uploaded", "sessionUploaded");
    combined_ = metric("Combined", "sessionCombined");
    overviewLayout->addLayout(totals);

    auto* chartHeader = new QHBoxLayout;
    chartHeader->addWidget(new QLabel("↓ Download    ↑ Upload", overview));
    chartHeader->addStretch();
    auto* range = new QComboBox(overview);
    range->setObjectName("statisticsChartRange");
    range->addItem("Last minute", 60); range->addItem("Last 5 minutes", 300); range->addItem("Last 15 minutes", 900);
    chartHeader->addWidget(range);
    overviewLayout->addLayout(chartHeader);
    graph_ = new TrafficGraph(overview, std::chrono::seconds(900), 1802);
    graph_->setObjectName("statisticsGraph");
    graph_->setMinimumHeight(120);
    connect(range, &QComboBox::currentIndexChanged, this, [range, this](int) { graph_->setTimeWindow(range->currentData().toInt()); });
    overviewLayout->addWidget(graph_, 1);

    auto* rateGrid = new QGridLayout;
    rateGrid->setHorizontalSpacing(18); rateGrid->setVerticalSpacing(6);
    const auto rateLabel = [&](int row, int column, const QString& name) {
        auto* label = selectable(name, overview); rateGrid->addWidget(label, row, column); return label;
    };
    rateGrid->addWidget(new QLabel("", overview), 0, 0);
    rateGrid->addWidget(new QLabel("Download", overview), 0, 1);
    rateGrid->addWidget(new QLabel("Upload", overview), 0, 2);
    rateGrid->addWidget(new QLabel("Current", overview), 1, 0);
    rateGrid->addWidget(new QLabel("Average while measured", overview), 2, 0);
    rateGrid->addWidget(new QLabel("Peak", overview), 3, 0);
    currentDownload_ = rateLabel(1, 1, "sessionCurrentDownload"); currentUpload_ = rateLabel(1, 2, "sessionCurrentUpload");
    averageDownload_ = rateLabel(2, 1, "sessionAverageDownload"); averageUpload_ = rateLabel(2, 2, "sessionAverageUpload");
    peakDownload_ = rateLabel(3, 1, "sessionPeakDownload"); peakUpload_ = rateLabel(3, 2, "sessionPeakUpload");
    rateGrid->setColumnStretch(1, 1); rateGrid->setColumnStretch(2, 1);
    overviewLayout->addLayout(rateGrid);
    auto* timing = new QHBoxLayout;
    elapsed_ = selectable("sessionElapsed", overview);
    measured_ = selectable("sessionMeasured", overview);
    sampleCount_ = selectable("sessionSampleCount", overview);
    timing->addWidget(elapsed_); timing->addWidget(measured_); timing->addWidget(sampleCount_);
    overviewLayout->addLayout(timing);
    coverage_ = new QProgressBar(overview);
    coverage_->setObjectName("sessionCoverage"); coverage_->setRange(0, 100); coverage_->setTextVisible(false); coverage_->setFixedHeight(5);
    overviewLayout->addWidget(coverage_);
    coverageText_ = new QLabel(overview); coverageText_->setProperty("muted", true); coverageText_->setWordWrap(true);
    overviewLayout->addWidget(coverageText_);
    auto* overviewScroll = new QScrollArea(pages_);
    overviewScroll->setWidgetResizable(true);
    overviewScroll->setFrameShape(QFrame::NoFrame);
    overviewScroll->setWidget(overview);
    pages_->addWidget(overviewScroll);

    auto* interfacePage = new QWidget(pages_);
    auto* interfaceLayout = new QVBoxLayout(interfacePage); interfaceLayout->setContentsMargins(22, 18, 22, 16);
    auto* interfaceTitle = new QLabel("Session by interface", interfacePage); interfaceTitle->setFont(titleFont);
    interfaceLayout->addWidget(interfaceTitle);
    breakdownNote_ = new QLabel("Only the selected interface contributes to session totals at any moment.", interfacePage);
    breakdownNote_->setWordWrap(true); breakdownNote_->setProperty("muted", true); interfaceLayout->addWidget(breakdownNote_);
    interfaces_ = table("sessionInterfaceTable", {"Interface", "Downloaded", "Uploaded", "Avg ↓", "Avg ↑", "Peak ↓", "Peak ↑", "Measured"}, interfacePage);
    interfaceLayout->addWidget(interfaces_, 1);
    interfaceLayout->addSpacing(10);
    interfaceLayout->addWidget(new QLabel("Available interfaces · system counters since interface reset", interfacePage));
    systemCounters_ = table("systemInterfaceTable", {"Interface", "State", "System received", "System sent"}, interfacePage);
    interfaceLayout->addWidget(systemCounters_, 1);
    pages_->addWidget(interfacePage);

    auto* activityPage = new QWidget(pages_);
    auto* activityLayout = new QVBoxLayout(activityPage); activityLayout->setContentsMargins(22, 18, 22, 16);
    auto* activityTitle = new QLabel("Recent activity", activityPage); activityTitle->setFont(titleFont);
    activityLayout->addWidget(activityTitle);
    auto* activityNote = new QLabel("Latest 120 samples. Missing, paused and reset intervals are shown without invented rates.", activityPage);
    activityNote->setWordWrap(true); activityNote->setProperty("muted", true); activityLayout->addWidget(activityNote);
    activityTable_ = table("recentActivityTable", {"Time", "Interface", "Download", "Upload", "Transferred", "State"}, activityPage);
    activityTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    activityTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    activityLayout->addWidget(activityTable_, 1);
    pages_->addWidget(activityPage);
    history_ = new HistoryPage(pages_);
    auto* historyScroll = new QScrollArea(pages_);
    historyScroll->setWidgetResizable(true); historyScroll->setFrameShape(QFrame::NoFrame);
    historyScroll->setWidget(history_); pages_->addWidget(historyScroll);
    connect(navigation_, &QListWidget::currentRowChanged, this, [this](int index) { pages_->setCurrentIndex(index); refresh(); });
    navigation_->setCurrentRow(0);
    statusBar()->showMessage("One interface at a time. LAN and VPN traffic may differ from ISP-billed usage.");
}

void StatisticsWindow::applyPreferences(const AppSettings& settings, bool paused, bool trayAvailable) {
    settings_ = settings; paused_ = paused;
    history_->setPreferences(settings.historyEnabled, settings.historyRetentionDays);
    const QSignalBlocker blockUnits(units_), blockPause(pauseAction_), blockClick(clickThroughAction_);
    units_->setCurrentIndex(settings.bits ? 1 : 0);
    pauseAction_->setChecked(paused); pauseAction_->setText(paused ? "Resume monitoring" : "Pause monitoring");
    clickThroughAction_->setEnabled(trayAvailable && supportsClickThrough());
    clickThroughAction_->setChecked(settings.clickThrough && trayAvailable && supportsClickThrough());
    const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const auto down = dark ? settings.downloadColor : settings.downloadColor.darker(170);
    const auto up = dark ? settings.uploadColor : settings.uploadColor.darker(170);
    history_->setSeriesColors(down, up);
    const auto background = dark ? "#19222d" : "#f4f7fa";
    const auto panel = dark ? "#202c38" : "#ffffff";
    const auto rail = dark ? "#151e28" : "#e6edf4";
    const auto text = dark ? "#eef3f8" : "#1d2a38";
    const auto muted = dark ? "#a8b8c8" : "#526479";
    const auto border = dark ? "#344455" : "#ced8e2";
    setStyleSheet(QString(
        "QMainWindow#statisticsWindow, QStackedWidget { background: %1; color: %4; }"
        "QFrame#navigationRail { background: %3; } QFrame#metricPanel { background: %2; border: 1px solid %6; border-radius: 6px; }"
        "QLabel { color: %4; background: transparent; border: none; } QLabel[muted=\"true\"] { color: %5; }"
        "QLabel#sessionDownloaded { color: %7; } QLabel#sessionUploaded { color: %8; }"
        "QListWidget { background: transparent; border: none; outline: 0; } QListWidget::item { padding: 9px 6px; border-radius: 4px; }"
        "QListWidget::item:selected { background: %6; color: %4; } QTableWidget { border: 1px solid %6; } QTableWidget::item { padding: 5px 8px; }"
        "QHeaderView::section { padding: 8px; border: none; border-bottom: 1px solid %6; }"
        "QToolBar { spacing: 7px; padding: 8px; border-bottom: 1px solid %6; }"
        "QProgressBar { background: %6; border: none; } QProgressBar::chunk { background: %7; }")
        .arg(background, panel, rail, text, muted, border, down.name(), up.name()));
    graph_->setAppearance(down, up, QColor(muted), settings.bits, settings.fixedScaleBps, settings.intervalMs);
    refreshAdapterSelector();
    if (isVisible()) refresh();
}

void StatisticsWindow::receive(const MonitorUpdate& update) {
    if (hasUpdate_ && latest_.session.started != update.session.started) {
        activity_.clear(); graph_->clear(); recorded_.reset();
    }
    latest_ = update; hasUpdate_ = true;
    if (!recorded_ || *recorded_ != update.sample.timestamp) {
        const auto delay = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - update.sample.timestamp).count();
        const auto utc = update.observedUtc
            ? QDateTime::fromMSecsSinceEpoch(std::chrono::duration_cast<std::chrono::milliseconds>(update.observedUtc->time_since_epoch()).count(), QTimeZone::utc())
            : QDateTime::currentDateTimeUtc().addMSecs(-delay);
        activity_.push_back({utc, update.sample, update.adapterName});
        while (activity_.size() > 120) activity_.pop_front();
        graph_->append(update.sample);
        recorded_ = update.sample.timestamp;
    }
    if (isVisible()) refresh();
}
void StatisticsWindow::selectSection(Section section) {
    navigation_->setCurrentRow(static_cast<int>(section));
}
void StatisticsWindow::addSection(const QString& name, QWidget* page) {
    auto* scroll=new QScrollArea(pages_);scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(page);pages_->addWidget(scroll);navigation_->addItem(name);
}
void StatisticsWindow::showStatus(const QString& text) { statusBar()->showMessage(text,30000); }

void StatisticsWindow::refreshAdapterSelector() {
    QList<QPair<QString, QString>> entries{{"Automatic (default route)", {}}};
    bool found = settings_.adapterId.isEmpty();
    for (const auto& adapter : latest_.adapters) {
        const auto id = QString::fromStdString(adapter.id);
        entries.append({QString::fromStdString(adapter.name) + (adapter.up ? " — connected" : " — disconnected"), id});
        found = found || id == settings_.adapterId;
    }
    if (!found) entries.append({"Unavailable interface (kept selected)", settings_.adapterId});
    bool changed = adapters_->count() != entries.size();
    for (int i = 0; !changed && i < entries.size(); ++i)
        changed = adapters_->itemText(i) != entries[i].first || adapters_->itemData(i).toString() != entries[i].second;
    const QSignalBlocker blocker(adapters_);
    if (changed) {
        adapters_->clear();
        for (const auto& entry : entries) adapters_->addItem(entry.first, entry.second);
    }
    adapters_->setCurrentIndex(adapters_->findData(settings_.adapterId));
}

void StatisticsWindow::refresh() {
    refreshAdapterSelector();
    const auto& stats = latest_.session;
    const auto& sample = latest_.sample;
    const auto name = QString::fromStdString(latest_.adapterName);
    const auto caption = name.isEmpty() ? sampleStateText(sample.state) : name + " · " + sampleStateText(sample.state);
    status_->setText(status_->fontMetrics().elidedText(caption, Qt::ElideRight, std::max(100, pages_->width() - 44)));
    status_->setToolTip(caption + (latest_.error.empty() ? QString() : "\n" + QString::fromStdString(latest_.error)));
    downloaded_->setText(formatBytes(static_cast<double>(stats.downloaded)));
    uploaded_->setText(formatBytes(static_cast<double>(stats.uploaded)));
    combined_->setText(formatBytes(static_cast<double>(stats.downloaded) + static_cast<double>(stats.uploaded)));
    currentDownload_->setText(sample.valid() ? formatRate(sample.downloadBps, settings_.bits) : QStringLiteral("—"));
    currentUpload_->setText(sample.valid() ? formatRate(sample.uploadBps, settings_.bits) : QStringLiteral("—"));
    averageDownload_->setText(average(stats.downloaded, stats.measuredSeconds, settings_.bits));
    averageUpload_->setText(average(stats.uploaded, stats.measuredSeconds, settings_.bits));
    peakDownload_->setText(stats.validSamples ? formatRate(stats.peakDownloadBps, settings_.bits) : QStringLiteral("—"));
    peakUpload_->setText(stats.validSamples ? formatRate(stats.peakUploadBps, settings_.bits) : QStringLiteral("—"));
    elapsed_->setText("Elapsed  " + duration(stats.elapsedSeconds));
    measured_->setText("Measured  " + duration(stats.measuredSeconds));
    sampleCount_->setText(QString("%1 valid samples").arg(stats.validSamples));
    const int percent = stats.elapsedSeconds > 0 ? std::clamp(qRound(100 * stats.measuredSeconds / stats.elapsedSeconds), 0, 100) : 0;
    coverage_->setValue(percent);
    coverageText_->setText(QString("%1% measured coverage. Pauses, initial baselines and sampling gaps are excluded from totals and averages.").arg(percent));
    refreshTables();
}

void StatisticsWindow::refreshTables() {
    if (pages_->currentIndex() == 1) {
        const auto& entries = latest_.session.interfaces;
        interfaces_->setRowCount(static_cast<int>(entries.size()));
        for (int row = 0; row < static_cast<int>(entries.size()); ++row) {
            const auto& entry = entries[row];
            cell(interfaces_, row, 0, QString::fromStdString(entry.name.empty() ? entry.id : entry.name), QString::fromStdString(entry.id));
            cell(interfaces_, row, 1, formatBytes(static_cast<double>(entry.downloaded)));
            cell(interfaces_, row, 2, formatBytes(static_cast<double>(entry.uploaded)));
            cell(interfaces_, row, 3, average(entry.downloaded, entry.measuredSeconds, settings_.bits));
            cell(interfaces_, row, 4, average(entry.uploaded, entry.measuredSeconds, settings_.bits));
            cell(interfaces_, row, 5, formatRate(entry.peakDownloadBps, settings_.bits));
            cell(interfaces_, row, 6, formatRate(entry.peakUploadBps, settings_.bits));
            cell(interfaces_, row, 7, duration(entry.measuredSeconds));
        }
        breakdownNote_->setText(latest_.session.interfaceBreakdownLimited
            ? "Interface breakdown reached its 128-interface limit. Overall session totals remain complete."
            : "Only the selected interface contributes to session totals at any moment.");
        systemCounters_->setRowCount(static_cast<int>(latest_.adapters.size()));
        for (int row = 0; row < static_cast<int>(latest_.adapters.size()); ++row) {
            const auto& entry = latest_.adapters[row];
            cell(systemCounters_, row, 0, QString::fromStdString(entry.name), QString::fromStdString(entry.id));
            cell(systemCounters_, row, 1, (entry.id == latest_.sample.adapterId ? "Selected · " : "") + QString(entry.up ? "Connected" : "Disconnected"));
            cell(systemCounters_, row, 2, entry.counters ? formatBytes(static_cast<double>(entry.counters->rx)) : QStringLiteral("—"));
            cell(systemCounters_, row, 3, entry.counters ? formatBytes(static_cast<double>(entry.counters->tx)) : QStringLiteral("—"));
        }
    } else if (pages_->currentIndex() == 2) {
        activityTable_->setRowCount(static_cast<int>(activity_.size()));
        int row = 0;
        for (auto it = activity_.rbegin(); it != activity_.rend(); ++it, ++row) {
            const auto& sample = it->sample;
            cell(activityTable_, row, 0, it->time.toLocalTime().toString("HH:mm:ss"));
            cell(activityTable_, row, 1, QString::fromStdString(it->adapterName), QString::fromStdString(sample.adapterId));
            cell(activityTable_, row, 2, sample.valid() ? formatRate(sample.downloadBps, settings_.bits) : QStringLiteral("—"));
            cell(activityTable_, row, 3, sample.valid() ? formatRate(sample.uploadBps, settings_.bits) : QStringLiteral("—"));
            cell(activityTable_, row, 4, sample.valid() ? formatBytes(static_cast<double>(sample.rxDelta) + static_cast<double>(sample.txDelta)) : QStringLiteral("—"));
            cell(activityTable_, row, 5, sampleStateText(sample.state));
        }
    }
}

QByteArray StatisticsWindow::csvSnapshot() const {
    QByteArray csv;
    const auto append = [&](const QStringList& fields) {
        QStringList escaped;
        for (const auto& field : fields) escaped.append(csvField(field));
        csv += escaped.join(',').toUtf8() + "\r\n";
    };
    append({"Record", "Time UTC", "Interface", "Interface ID", "State", "Downloaded bytes", "Uploaded bytes", "Measured seconds", "Elapsed seconds",
            "Average download B/s", "Average upload B/s", "Peak download B/s", "Peak upload B/s", "Current download B/s", "Current upload B/s", "Valid samples"});
    const auto aggregate = [&](const QString& kind, const QString& name, const QString& id, std::uint64_t rx, std::uint64_t tx, double measured, double peakRx, double peakTx, std::uint64_t samples) {
        append({kind, QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs), name, id, {}, QString::number(rx), QString::number(tx),
            QString::number(measured, 'f', 6), kind == "Session" ? QString::number(latest_.session.elapsedSeconds, 'f', 6) : QString(),
            measured > 0 ? QString::number(static_cast<double>(rx) / measured, 'f', 6) : QString(),
            measured > 0 ? QString::number(static_cast<double>(tx) / measured, 'f', 6) : QString(),
            samples ? QString::number(peakRx, 'f', 6) : QString(), samples ? QString::number(peakTx, 'f', 6) : QString(), {}, {}, QString::number(samples)});
    };
    const auto& stats = latest_.session;
    aggregate("Session", "Selected interfaces over time", {}, stats.downloaded, stats.uploaded, stats.measuredSeconds,
              stats.peakDownloadBps, stats.peakUploadBps, stats.validSamples);
    for (const auto& entry : stats.interfaces)
        aggregate("Interface", QString::fromStdString(entry.name.empty() ? entry.id : entry.name), QString::fromStdString(entry.id), entry.downloaded, entry.uploaded,
                  entry.measuredSeconds, entry.peakDownloadBps, entry.peakUploadBps, entry.validSamples);
    if (stats.interfaceBreakdownLimited)
        append({"Notice", {}, {}, {}, "Interface breakdown limited to 128 identities; overall session totals remain complete", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
    for (const auto& entry : activity_) {
        const auto& sample = entry.sample;
        append({"Sample", entry.time.toString(Qt::ISODateWithMs), QString::fromStdString(entry.adapterName), QString::fromStdString(sample.adapterId), sampleStateText(sample.state),
            sample.valid() ? QString::number(sample.rxDelta) : QString(), sample.valid() ? QString::number(sample.txDelta) : QString(),
            sample.valid() ? QString::number(sample.measuredSeconds, 'f', 6) : QString(), {}, {}, {}, {}, {},
            sample.valid() ? QString::number(sample.downloadBps, 'f', 6) : QString(),
            sample.valid() ? QString::number(sample.uploadBps, 'f', 6) : QString(), {}});
    }
    return csv;
}
void StatisticsWindow::exportCsv() {
    const auto path = QFileDialog::getSaveFileName(this, "Export session statistics", "NetMeter-session.csv", "CSV files (*.csv)");
    if (path.isEmpty()) return;
    QSaveFile file(path);
    const auto contents = csvSnapshot();
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit())
        QMessageBox::warning(this, "Export failed", "Could not save the CSV file. Check the destination and available disk space.");
    else statusBar()->showMessage("Session statistics exported to " + path, 8000);
}
void StatisticsWindow::resetSession() {
    if (QMessageBox::question(this, "Reset session?", "This clears current-session totals and recent activity. Export CSV first if you want to keep them.",
                              QMessageBox::Reset | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Reset)
        emit resetRequested();
}
void StatisticsWindow::restoreWindowGeometry(const QByteArray& geometry, QSize fallbackSize) {
    resize(fallbackSize);
    if (!isWayland() && !geometry.isEmpty()) restoreGeometry(geometry);
    if (auto* screen = this->screen()) {
        const auto available = screen->availableGeometry();
        resize(size().boundedTo(available.size()));
        if (!isWayland() && !available.contains(frameGeometry().center()))
            move(available.center() - rect().center());
    }
}
// QWidget closes by hiding without deleting this reusable window. Accepting the
// event also lets QApplication complete an explicit quit while it is visible.
void StatisticsWindow::closeEvent(QCloseEvent* event) { event->accept(); }
void StatisticsWindow::fitToAvailableScreen() {
    auto* screen = this->screen();
    if (!screen || isMaximized() || isFullScreen()) return;
    const auto available = screen->availableGeometry();
    const QSize margins(std::max(0, frameGeometry().width() - width()), std::max(0, frameGeometry().height() - height()));
    resize(size().boundedTo((available.size() - margins).expandedTo(QSize(1, 1))));
    if (!isWayland()) {
        const auto frame = frameGeometry();
        const QPoint safe(std::clamp(frame.x(), available.left(), std::max(available.left(), available.right() - frame.width() + 1)),
                          std::clamp(frame.y(), available.top(), std::max(available.top(), available.bottom() - frame.height() + 1)));
        if (frame.topLeft() != safe) move(safe);
    }
}
void StatisticsWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    refresh();
    QTimer::singleShot(0, this, &StatisticsWindow::fitToAvailableScreen);
}
} // namespace netmeter
