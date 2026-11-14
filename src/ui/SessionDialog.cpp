#include "SessionDialog.h"
#include "core/UnitFormatter.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace netmeter {
SessionDialog::SessionDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("NetMeter session statistics");
    setMinimumWidth(365);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    const auto label = [&](const QString& text) {
        auto* value = new QLabel("—", this);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(text, value);
        return value;
    };
    downloaded_ = label("Downloaded");
    uploaded_ = label("Uploaded");
    combined_ = label("Combined");
    duration_ = label("Elapsed (includes pauses)");
    current_ = label("Current ↓ / ↑");
    peaks_ = label("Peak ↓ / ↑");
    layout->addLayout(form);
    auto* note = new QLabel("Totals include only continuous, valid samples since the last reset. Pauses and sampling gaps are excluded.", this);
    note->setWordWrap(true);
    layout->addWidget(note);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto* reset = buttons->addButton("Reset session", QDialogButtonBox::ResetRole);
    connect(reset, &QPushButton::clicked, this, &SessionDialog::resetRequested);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::hide);
    layout->addWidget(buttons);
}
void SessionDialog::receive(const MonitorUpdate& update, bool bits) {
    const auto& stats = update.session;
    downloaded_->setText(formatBytes(static_cast<double>(stats.downloaded)));
    uploaded_->setText(formatBytes(static_cast<double>(stats.uploaded)));
    combined_->setText(formatBytes(static_cast<double>(stats.downloaded) + static_cast<double>(stats.uploaded)));
    const auto seconds = static_cast<qint64>(stats.elapsedSeconds);
    duration_->setText(QString("%1:%2:%3").arg(seconds / 3600).arg((seconds / 60) % 60, 2, 10, QChar('0'))
                          .arg(seconds % 60, 2, 10, QChar('0')));
    current_->setText(update.sample.valid()
        ? formatRate(update.sample.downloadBps, bits) + " / " + formatRate(update.sample.uploadBps, bits)
        : sampleStateText(update.sample.state));
    peaks_->setText(formatRate(stats.peakDownloadBps, bits) + " / " + formatRate(stats.peakUploadBps, bits));
}
} // namespace netmeter
