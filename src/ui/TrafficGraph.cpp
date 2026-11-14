#include "TrafficGraph.h"
#include "core/UnitFormatter.h"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace netmeter {
TrafficGraph::TrafficGraph(QWidget* parent, std::chrono::seconds retention, std::size_t capacity)
    : QWidget(parent), buffer_(retention, capacity), retentionSeconds_(static_cast<int>(retention.count())) {
    setMinimumHeight(70);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAccessibleName("60-second traffic graph");
}
void TrafficGraph::setTimeWindow(int seconds) {
    windowSeconds_ = std::clamp(seconds, 1, std::max(1, retentionSeconds_));
    setAccessibleName(QString("%1-second traffic graph").arg(windowSeconds_));
    update();
}
void TrafficGraph::append(const TrafficSample& sample) {
    buffer_.append(sample);
    update();
}
void TrafficGraph::clear() {
    buffer_.clear();
    update();
}
void TrafficGraph::setAppearance(QColor download, QColor upload, QColor text, bool bits, double fixedScaleBps, int intervalMs) {
    download_ = download;
    upload_ = upload;
    text_ = text;
    bits_ = bits;
    fixedScaleBps_ = fixedScaleBps;
    intervalMs_ = intervalMs;
    update();
}
void TrafficGraph::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF plot = QRectF(rect()).adjusted(1, 20, -1, -18);
    if (plot.width() <= 0 || plot.height() <= 0) return;
    QColor grid = text_;
    grid.setAlpha(45);
    painter.setPen(QPen(grid, 1));
    for (int i = 0; i <= 3; ++i) {
        const double y = plot.top() + plot.height() * i / 3;
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }
    for (int i = 0; i <= 4; ++i) {
        const double x = plot.left() + plot.width() * i / 4;
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }
    double maximum = 1024;
    bool hasValid = false;
    const auto end = buffer_.samples().empty() ? Clock::now() : buffer_.samples().back().timestamp;
    for (const auto& sample : buffer_.samples()) {
        if (sample.valid() && end - sample.timestamp <= std::chrono::seconds(windowSeconds_)) {
            hasValid = true;
            maximum = std::max({maximum, sample.downloadBps, sample.uploadBps});
        }
    }
    const double scale = fixedScaleBps_ > 0 ? fixedScaleBps_ : maximum * 1.15;
    painter.setPen(text_);
    auto captionFont = font();
    captionFont.setPointSizeF(std::max(7.0, captionFont.pointSizeF() - 1));
    painter.setFont(captionFont);
    painter.drawText(QRectF(0, 0, width(), 17), Qt::AlignRight | Qt::AlignVCenter, formatRate(scale, bits_));
    const auto durationText = windowSeconds_ < 60 ? QString("%1 s").arg(windowSeconds_)
                                               : QString("%1 min").arg(windowSeconds_ / 60);
    painter.drawText(QRectF(0, height() - 17, width(), 17), Qt::AlignLeft | Qt::AlignVCenter, durationText);
    painter.drawText(QRectF(0, height() - 17, width(), 17), Qt::AlignRight | Qt::AlignVCenter, "now");
    if (!hasValid) {
        const auto text = buffer_.samples().empty() ? QStringLiteral("Waiting for network samples")
                                                  : sampleStateText(buffer_.samples().back().state);
        painter.drawText(plot, Qt::AlignCenter, text);
        return;
    }
    painter.save();
    painter.setClipRect(plot);
    const auto drawSeries = [&](bool download, const QColor& color) {
        QPainterPath path;
        bool connected = false;
        TimePoint previous;
        for (const auto& sample : buffer_.samples()) {
            if (!sample.valid()) {
                connected = false;
                continue;
            }
            const double age = std::chrono::duration<double>(end - sample.timestamp).count();
            if (age > windowSeconds_) { connected = false; continue; }
            const double x = plot.right() - age * plot.width() / windowSeconds_;
            const double value = download ? sample.downloadBps : sample.uploadBps;
            const double y = plot.bottom() - std::clamp(value / scale, 0.0, 1.0) * plot.height();
            if (!connected || sample.timestamp - previous > std::chrono::milliseconds(std::max(2500, intervalMs_ * 3)))
                path.moveTo(x, y);
            else
                path.lineTo(x, y);
            connected = true;
            previous = sample.timestamp;
        }
        painter.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(path);
    };
    drawSeries(true, download_);
    drawSeries(false, upload_);
    painter.restore();
}
} // namespace netmeter
