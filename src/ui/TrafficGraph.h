#pragma once
#include "core/SampleBuffer.h"
#include <QColor>
#include <QWidget>

namespace netmeter {
class TrafficGraph : public QWidget {
    Q_OBJECT
public:
    explicit TrafficGraph(QWidget* parent = nullptr);
    void append(const TrafficSample& sample);
    void clear();
    void setAppearance(QColor download, QColor upload, QColor text, bool bits, double fixedScaleBps, int intervalMs);
    const SampleBuffer& buffer() const { return buffer_; }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    SampleBuffer buffer_;
    QColor download_{"#55B6F7"};
    QColor upload_{"#66D6A3"};
    QColor text_{"#9BAABB"};
    bool bits_ = false;
    double fixedScaleBps_ = 0;
    int intervalMs_ = 1000;
};
} // namespace netmeter
